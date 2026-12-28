#include "ClassEmail.h"
#include "IniciarCurl.h"
#include "Util.h"
#include <wx/base64.h>
#include <wx/datetime.h>
#include <wx/tokenzr.h>
#include <wx/wxcrt.h>
#include <algorithm>
#include <memory>
#include <random>

static const long SEGUNDOS_CONECTAR = 20, SEGUNDOS_ENVIO = 180;

ClassEmail::Conta ClassEmail::DaEmpresa(ClassDatabase& database, const wxString& empresa)
{
    const DataSet dados = database.Execute("SELECT e.email_servidor, e.email_seguranca, e.email_porta, e.email_usuario, e.email_senha, e.email_remetente, "
        "e.email_nome, e.email_copia, p.nome FROM empresa e JOIN pessoa p ON p.id = e.id_pessoa WHERE e.id_pessoa = " + database.Escapar(empresa));
    if (dados.linhas.empty() || dados.linhas[0][0].empty()) {
        throw ERPException(L"A empresa ainda não tem a conta que envia os e-mails. Preencha a aba Envio de e-mail do cadastro dela.");
    }
    const std::vector<wxString>& linha = dados.linhas[0];
    Conta conta;
    conta.servidor = linha[0];
    conta.starttls = linha[1].empty() ? linha[2] != "465" : linha[1] == "S";
    if (!linha[2].ToInt(&conta.porta)) {
        conta.porta = conta.starttls ? 587 : 465;
    }
    conta.usuario = linha[3];
    conta.senha = linha[4].empty() ? wxString() : Decifrar(linha[4]);
    conta.remetente = linha[5].empty() ? linha[3] : linha[5];
    conta.nome = linha[6].empty() ? linha[8] : linha[6];
    conta.copia = linha[7];
    return conta;
}

// So o que se ve em um endereco comum. Quem diz se ele existe e o servidor.
static bool Valido(const wxString& endereco)
{
    const wxString nome = endereco.BeforeFirst('@'), dominio = endereco.AfterFirst('@');
    const auto comum = [](const wxUniChar letra) {
        const wxUint32 codigo = letra.GetValue();
        return codigo > 0x20 && codigo < 0x7F && !wxString("<>()[]\\\",;:").Contains(letra);
    };
    return !nome.empty() && dominio.Contains(".") && !dominio.StartsWith(".") && !dominio.EndsWith(".") && !dominio.Contains("..") &&
        !dominio.Contains("@") && std::all_of(endereco.begin(), endereco.end(), comum);
}

std::vector<wxString> ClassEmail::Enderecos(const wxString& texto)
{
    std::vector<wxString> enderecos;
    for (const wxString& endereco : wxStringTokenize(texto, ",; \t\r\n", wxTOKEN_STRTOK)) {
        if (!Valido(endereco)) {
            throw ERPException(wxString::Format(L"\"%s\" não é um endereço de e-mail.", endereco));
        }
        if (std::find(enderecos.begin(), enderecos.end(), endereco) == enderecos.end()) {
            enderecos.push_back(endereco);
        }
    }
    return enderecos;
}

// ---- Cabecalhos

// Um texto com acentos (RFC 2047), em pedacos de ate 75 letras. As quebras de linha viram espacos: elas comecariam outro
// cabecalho.
static std::string Codificar(wxString texto)
{
    for (const char* quebra : { "\r", "\n", "\t" }) {
        texto.Replace(quebra, " ");
    }
    std::string pronto, pedaco;
    const auto fechar = [&] {
        pronto += (pronto.empty() ? "=?UTF-8?B?" : " =?UTF-8?B?") + wxBase64Encode(pedaco.data(), pedaco.size()).utf8_string() + "?=";
        pedaco.clear();
    };
    for (const wxUniChar letra : texto) {
        const std::string codigo = wxString(letra).utf8_string();
        if (pedaco.size() + codigo.size() > 45) {
            fechar();
        }
        pedaco += codigo;
    }
    if (!pedaco.empty()) {
        fechar();
    }
    return pronto;
}

static std::string Agora(void) // em ingles, como pede a norma
{
    static const char* const DIAS[] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
    static const char* const MESES[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    const wxDateTime agora = wxDateTime::Now().ToUTC();
    return wxString::Format("%s, %02d %s %d %s +0000", DIAS[agora.GetWeekDay()], static_cast<int>(agora.GetDay()), MESES[agora.GetMonth()],
        agora.GetYear(), agora.FormatISOTime()).utf8_string();
}

static std::string NovoId(void)
{
    std::random_device sorteio;
    return wxString::Format("%08x%08x%08x", sorteio(), sorteio(), sorteio()).utf8_string();
}

// ---- Envio

namespace {
    struct Envio // tudo o que a outra thread usa
    {
        std::string url, usuario, senha, remetente, confiar, texto;
        bool starttls = true;
        std::vector<std::string> destinos, cabecalhos;
        std::vector<std::pair<std::string, std::string>> anexos; // nome e conteudo
        int codigo = 0; // CURLcode
        long resposta = 0; // do servidor
        std::string detalhe;
    };
}

using Lista = std::unique_ptr<curl_slist, decltype(&curl_slist_free_all)>;

static Lista FazerLista(const std::vector<std::string>& textos)
{
    curl_slist* lista = nullptr;
    for (const std::string& texto : textos) {
        lista = curl_slist_append(lista, texto.c_str());
    }
    return Lista(lista, &curl_slist_free_all);
}

static void Conectar(Envio& envio)
{
    const std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(curl_easy_init(), &curl_easy_cleanup);
    const Lista destinos = FazerLista(envio.destinos), cabecalhos = FazerLista(envio.cabecalhos);
    if (!curl) {
        envio.codigo = CURLE_FAILED_INIT;
        return;
    }
    const std::unique_ptr<curl_mime, decltype(&curl_mime_free)> partes(curl_mime_init(curl.get()), &curl_mime_free);
    curl_mimepart* parte = curl_mime_addpart(partes.get());
    curl_mime_data(parte, envio.texto.data(), envio.texto.size());
    curl_mime_type(parte, "text/plain; charset=utf-8");
    curl_mime_encoder(parte, "base64");
    for (const auto& anexo : envio.anexos) {
        parte = curl_mime_addpart(partes.get());
        curl_mime_data(parte, anexo.second.data(), anexo.second.size());
        curl_mime_filename(parte, anexo.first.c_str());
        curl_mime_type(parte, wxString(anexo.first).EndsWith(".pdf") ? "application/pdf" : "application/xml");
        curl_mime_encoder(parte, "base64");
    }

    char detalhe[CURL_ERROR_SIZE] = {};
    const curl_blob confiar = { const_cast<char*>(envio.confiar.data()), envio.confiar.size(), CURL_BLOB_NOCOPY };
    curl_easy_setopt(curl.get(), CURLOPT_ERRORBUFFER, detalhe);
    curl_easy_setopt(curl.get(), CURLOPT_URL, envio.url.c_str());
    curl_easy_setopt(curl.get(), CURLOPT_PROTOCOLS_STR, envio.starttls ? "smtp" : "smtps");
    curl_easy_setopt(curl.get(), CURLOPT_USE_SSL, static_cast<long>(CURLUSESSL_ALL)); // a senha nunca vai sem criptografia
    curl_easy_setopt(curl.get(), CURLOPT_SSLVERSION, static_cast<long>(CURL_SSLVERSION_TLSv1_2));
    curl_easy_setopt(curl.get(), CURLOPT_SSL_OPTIONS, static_cast<long>(CURLSSLOPT_NATIVE_CA)); // no Windows, as autoridades dele
    if (!envio.confiar.empty()) {
        curl_easy_setopt(curl.get(), CURLOPT_CAINFO_BLOB, &confiar);
    }
    if (!envio.usuario.empty()) {
        curl_easy_setopt(curl.get(), CURLOPT_USERNAME, envio.usuario.c_str());
        curl_easy_setopt(curl.get(), CURLOPT_PASSWORD, envio.senha.c_str());
    }
    curl_easy_setopt(curl.get(), CURLOPT_MAIL_FROM, envio.remetente.c_str());
    curl_easy_setopt(curl.get(), CURLOPT_MAIL_RCPT, destinos.get());
    curl_easy_setopt(curl.get(), CURLOPT_HTTPHEADER, cabecalhos.get());
    curl_easy_setopt(curl.get(), CURLOPT_MIMEPOST, partes.get());
    curl_easy_setopt(curl.get(), CURLOPT_CONNECTTIMEOUT, SEGUNDOS_CONECTAR);
    curl_easy_setopt(curl.get(), CURLOPT_TIMEOUT, SEGUNDOS_ENVIO);
    curl_easy_setopt(curl.get(), CURLOPT_NOSIGNAL, 1L); // roda em outra thread
    envio.codigo = curl_easy_perform(curl.get());
    envio.detalhe = detalhe;
    curl_easy_getinfo(curl.get(), CURLINFO_RESPONSE_CODE, &envio.resposta);
}

static wxString Falha(const Envio& envio)
{
    wxString texto;
    switch (envio.codigo) {
    case CURLE_COULDNT_RESOLVE_HOST:
        texto = L"O servidor de e-mail não foi encontrado. Confira o endereço dele e se este computador está com internet.";
        break;
    case CURLE_COULDNT_CONNECT:
        texto = L"Não foi possível conectar com o servidor de e-mail. Confira o endereço e a porta.";
        break;
    case CURLE_OPERATION_TIMEDOUT:
        texto = L"O servidor de e-mail demorou demais para responder. Confira a porta e a segurança.";
        break;
    case CURLE_LOGIN_DENIED:
        texto = L"O servidor de e-mail não aceitou o usuário e a senha. Alguns provedores, como o Gmail, pedem uma senha de app no lugar da senha comum.";
        break;
    case CURLE_USE_SSL_FAILED:
        texto = L"O servidor de e-mail não aceitou a conexão com criptografia. Confira a porta e a segurança.";
        break;
    case CURLE_SSL_CONNECT_ERROR:
        texto = L"Não foi possível abrir a conexão segura com o servidor de e-mail. Confira a porta e a segurança.";
        break;
    case CURLE_PEER_FAILED_VERIFICATION:
        texto = L"O certificado do servidor de e-mail não é reconhecido por este computador, e nada foi enviado.";
        break;
    default:
        texto = envio.detalhe.find("RCPT") != std::string::npos ? L"O servidor de e-mail recusou o endereço para onde vai a mensagem." :
            envio.resposta >= 400 ? L"O servidor de e-mail recusou a mensagem." : L"A conexão com o servidor de e-mail caiu.";
    }
    return L"O e-mail não foi enviado.\n\n" + texto + (envio.detalhe.empty() ? wxString() :
        " (" + wxString(envio.detalhe.c_str(), wxConvWhateverWorks) + ")"); // o do Windows nao vem em UTF-8
}

void ClassEmail::Enviar(const Conta& conta, const Mensagem& mensagem, const Executor& executor)
{
    const std::vector<wxString> para = Enderecos(mensagem.para), copia = Enderecos(conta.copia), remetente = Enderecos(conta.remetente);
    if (para.empty()) {
        throw ERPException(L"Preencha para quem vai o e-mail.");
    }
    if (remetente.size() != 1) {
        throw ERPException(L"O e-mail do remetente não está certo. Acerte na aba Envio de e-mail do cadastro da empresa.");
    }
    if (std::any_of(conta.servidor.begin(), conta.servidor.end(), [](const wxUniChar letra) { return !wxIsalnum(letra) && letra != '.' && letra != '-'; })) {
        throw ERPException(wxString::Format(L"\"%s\" não é o endereço de um servidor. Ele é só o nome, como smtp.gmail.com.", conta.servidor));
    }
    IniciarCurl();
    Envio envio;
    envio.starttls = conta.starttls;
    envio.url = wxString::Format("%s://%s:%d", conta.starttls ? "smtp" : "smtps", conta.servidor, conta.porta).utf8_string();
    envio.usuario = conta.usuario.utf8_string();
    envio.senha = conta.senha.utf8_string();
    envio.confiar = conta.confiar;
    envio.remetente = "<" + remetente[0].utf8_string() + ">";
    std::string destinos;
    for (const wxString& endereco : para) {
        destinos += (destinos.empty() ? "" : ", ") + endereco.utf8_string();
        envio.destinos.push_back("<" + endereco.utf8_string() + ">");
    }
    for (const wxString& endereco : copia) { // so na entrega: nao aparece na mensagem
        envio.destinos.push_back("<" + endereco.utf8_string() + ">");
    }
    envio.cabecalhos = { "Date: " + Agora(), "From: " + Codificar(conta.nome) + " " + envio.remetente, "To: " + destinos,
        "Subject: " + Codificar(mensagem.assunto), "Message-ID: <" + NovoId() + "@" + remetente[0].AfterFirst('@').utf8_string() + ">" };
    wxString texto = mensagem.texto;
    texto.Replace("\r\n", "\n");
    texto.Replace("\n", "\r\n");
    envio.texto = texto.utf8_string();
    for (const Anexo& anexo : mensagem.anexos) {
        envio.anexos.push_back({ anexo.nome.utf8_string(), anexo.conteudo });
    }

    const auto trabalho = [&envio] { Conectar(envio); };
    if (executor) {
        executor(trabalho);
    }
    else {
        trabalho();
    }
    if (envio.codigo != CURLE_OK) {
        throw ERPException(Falha(envio));
    }
}
