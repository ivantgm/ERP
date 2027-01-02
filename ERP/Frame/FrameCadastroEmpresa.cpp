#include "FrameCadastroEmpresa.h"
#include "ClassEmail.h"
#include "ClassSefaz.h"
#include "FrameComunicacao.h"
#include "FrameEspera.h"
#include "FramePesquisaEmpresa.h"
#include "Decimal.h"
#include "Util.h"
#include "Vigencia.h"
#include <set>

using Json = FrameCadastroEmpresa::Json;

static const Json::json_pointer CAMPO_PFX("/emissao/pfx");
static const Json::json_pointer CAMPO_SENHA("/emissao/senha_pfx");
static const Json::json_pointer CAMPO_SIMULADOR("/emissao/simulador");
static const Json::json_pointer CAMPO_SENHA_EMAIL("/email/senha");
static const Json::json_pointer CAMPO_CRT("/fiscal/crt");
static const Json::json_pointer CAMPO_REGIME("/fiscal/regime_ibs_cbs");
static const Json::json_pointer LISTA_SIMPLES("/fiscal/simples");
static const Json::json_pointer LISTA_IE_ST("/fiscal/ie_st");

FrameCadastroEmpresa::FrameCadastroEmpresa(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastroPessoa(parent, "empresa", database)
{
    AdicionarBotao("Testar Sefa&z", wxART_TIP, [this] { TestarSefaz(); });
    AdicionarBotao("Testar e-&mail", wxART_TIP, [this] { TestarEmail(); });
    AdicionarBotao(L"Com&unicação", wxART_REPORT_VIEW, [this] {
        FrameComunicacao(this, Database(), Cadastro().Chave(Registro()), wxString()).ShowModal();
    });
    SetSize(FromDIP(wxSize(1040, 740))); // com todas as abas e sem a barra de rolagem
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroEmpresa::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaEmpresa>(this, Database());
}

void FrameCadastroEmpresa::AoMudarModo(void)
{
    if (GetModo() == Modo::Edicao && !TextoDoJson(Registro().at(CAMPO_PFX)).empty()) {
        Formulario()->SetTextoVazio(CAMPO_SENHA, L"(sem mudar)");
    }
    if (GetModo() == Modo::Edicao && !TextoDoJson(Registro().at("email").at("servidor")).empty()) {
        Formulario()->SetTextoVazio(CAMPO_SENHA_EMAIL, L"(sem mudar)");
    }
    Formulario()->AoMudar([this](const Json::json_pointer& campo) { // o formulario e refeito a cada registro
        if (campo != CAMPO_CRT || GetModo() != Modo::Novo) {
            return;
        }
        // No regime normal, o ICMS, o IBS e a CBS viram credito, e nao custo.
        const wxString crt = TextoDoJson(Formulario()->LerTela().at(CAMPO_CRT));
        const bool normal = crt == "2" || crt == "3";
        Formulario()->Preencher(Json::json_pointer("/compras/ibs_cbs"), !normal);
        Formulario()->Preencher(Json::json_pointer("/compras/icms_credito"), normal);
    });
}

void FrameCadastroEmpresa::AntesDeGravar(Json& registro)
{
    FrameCadastroPessoa::AntesDeGravar(registro);
    for (const char* campo : { "numero_ult_nfe", "serie_nfe", "numero_ult_nfce", "serie_nfce" }) {
        const Json::json_pointer caminho = Json::json_pointer("/emissao") / campo;
        if (TextoDoJson(registro.at(caminho)).StartsWith("-")) {
            throw CampoException(L"O número e a série não podem ser negativos.", caminho.to_string());
        }
    }
    for (const char* campo : { "/compras/tolerancia_preco", "/compras/tolerancia_quantidade" }) {
        Json& tolerancia = registro.at(Json::json_pointer(campo));
        const Decimal valor = Decimal::DoJson(tolerancia); // vazia e zero
        if (valor.Sinal() < 0 || valor > 100) {
            throw CampoException(L"A tolerância vai de 0 a 100%.", campo);
        }
        tolerancia = valor.Json();
    }
    ConferirRegime(registro);
    ConferirListas(registro);
    const wxString simulador = TextoDoJson(registro.at(CAMPO_SIMULADOR));
    if (!simulador.empty() && !simulador.StartsWith("https://")) {
        throw CampoException(L"O endereço do simulador começa com https://, como https://127.0.0.1:8443.", CAMPO_SIMULADOR.to_string());
    }
    // A senha e do certificado: sem ele, nao fica nenhuma.
    if (TextoDoJson(registro.at(CAMPO_PFX)).empty()) {
        if (!TextoDoJson(registro.at(CAMPO_SENHA)).empty()) {
            throw CampoException(L"Escolha o arquivo do certificado, ou apague a senha dele.", CAMPO_PFX.to_string());
        }
        registro.at(CAMPO_SENHA) = nullptr;
    }
    ConferirCertificado(registro);
    ConferirEmail(registro);
}

void FrameCadastroEmpresa::ConferirEmail(Json& registro) const
{
    const Json& email = registro.at("email");
    const wxString porta = TextoDoJson(email.at("porta"));
    long numero = 0;
    if (!porta.empty() && (!porta.ToLong(&numero) || numero < 1 || numero > 65535)) {
        throw CampoException(L"A porta vai de 1 a 65535. As mais comuns são a 587 e a 465.", "/email/porta");
    }
    if (TextoDoJson(email.at("servidor")).empty()) { // sem a conta, nao fica nenhuma senha
        registro.at(CAMPO_SENHA_EMAIL) = nullptr;
        return;
    }
    const wxString remetente = TextoDoJson(email.at(TextoDoJson(email.at("remetente")).empty() ? "usuario" : "remetente"));
    const auto conferir = [](const char* campo, const wxString& enderecos, bool requerido) {
        try {
            if (ClassEmail::Enderecos(enderecos).empty() && requerido) {
                throw ERPException(L"Preencha o e-mail do remetente ou o usuário.");
            }
        }
        catch (const ERPException& e) {
            throw CampoException(e.Mensagem(), campo);
        }
    };
    conferir("/email/remetente", remetente, true);
    conferir("/email/copia", TextoDoJson(email.at("copia")), false);
}

void FrameCadastroEmpresa::ConferirCertificado(const Json& registro)
{
    const bool novo = GetModo() == Modo::Novo;
    const wxString pfx = TextoDoJson(registro.at(CAMPO_PFX));
    wxString senha = TextoDoJson(registro.at(CAMPO_SENHA));
    if (pfx.empty() || (!novo && senha.empty() && pfx == TextoDoJson(Registro().at(CAMPO_PFX)))) {
        return;
    }
    if (!novo && senha.empty()) { // em branco, continua a do banco
        const DataSet dados = Database()->Execute("SELECT senha_pfx FROM empresa WHERE id_pessoa = " + Database()->Escapar(Cadastro().Chave(registro)));
        senha = dados.linhas.empty() || dados.linhas[0][0].empty() ? wxString() : Decifrar(dados.linhas[0][0]);
    }
    wxString aviso;
    try {
        const ClassCertificado certificado(pfx, senha);
        const wxString documento = TextoDoJson(registro.at("cpf_cnpj"));
        if (certificado.Fim() < wxDateTime::Now()) {
            aviso = wxString::Format(L"O certificado venceu em %s. Com ele, a empresa não consegue emitir notas.", certificado.Fim().Format("%d/%m/%Y"));
        }
        else if (!certificado.CNPJ().empty() && certificado.CNPJ().Left(8) != documento.Left(8)) { // serve o da matriz
            aviso = wxString::Format(L"O certificado é de %s, e a empresa tem outro CNPJ. A Sefaz não vai aceitar as notas.", certificado.Nome());
        }
    }
    catch (const ERPException& e) {
        throw CampoException(e.Mensagem(), CAMPO_SENHA.to_string());
    }
    if (!aviso.empty()) {
        wxMessageBox(aviso + L"\n\nO cadastro vai ser gravado assim mesmo.", "Certificado", wxOK | wxICON_WARNING, this);
    }
}

// O endereco, o certificado e a conexao, sem precisar de uma nota. A NF-e e a NFC-e tem enderecos diferentes.
void FrameCadastroEmpresa::TestarSefaz(void)
{
    const Json& emissao = Registro().at("emissao");
    std::vector<wxString> modelos;
    if (emissao.at("utiliza_nfe") == true || emissao.at("utiliza_nfce") != true) {
        modelos.push_back("55");
    }
    if (emissao.at("utiliza_nfce") == true) {
        modelos.push_back("65");
    }
    wxString texto, certificado;
    bool certo = true;
    for (const wxString& modelo : modelos) {
        ClassSefaz sefaz(*Database(), Cadastro().Chave(Registro()), modelo, [this](const std::function<void(void)>& tarefa) {
            FrameEspera::Esperar(this, "Esperando a resposta da Sefaz...", tarefa);
        });
        const ClassSefaz::Resposta resposta = sefaz.Status();
        const wxString nome = modelo == "65" ? "NFC-e" : "NF-e";
        certo = certo && resposta.cstat == 107;
        texto += (resposta.cstat == 107 ? wxString::Format(L"%s: %s está funcionando, em homologação.", nome, sefaz.Simulador() ? wxString("o simulador") :
            "a Sefaz de " + sefaz.UF()) : nome + L": o teste não deu certo.") + "\n" + resposta.Texto() + "\n\n";
        if (modelo == "55" && resposta.http) { // desligada e o normal dela
            sefaz.Contingencia(true);
            const ClassSefaz::Resposta da_svc = sefaz.Status();
            texto += L"Contingência da NF-e, pela " + ClassSefaz::NomeSVC(ClassSefaz::FormaSVC(sefaz.UF())) + ": " + (da_svc.cstat == 107 ? wxString(L"ligada.") :
                da_svc.cstat == 113 || da_svc.cstat == 114 ? wxString(L"desligada, que é o normal com a Sefaz do estado funcionando.") :
                L"não foi possível saber. " + da_svc.Texto()) + "\n\n";
        }
        certificado = wxString::Format(L"Certificado: %s, válido até %s.", sefaz.Certificado().Nome(), sefaz.Certificado().Fim().Format("%d/%m/%Y"));
    }
    wxMessageBox(texto + certificado, "Testar Sefaz", wxOK | (certo ? wxICON_INFORMATION : wxICON_WARNING), this);
}

// Para o proprio remetente, para ninguem mais receber.
void FrameCadastroEmpresa::TestarEmail(void)
{
    ClassEmail::Conta conta = ClassEmail::DaEmpresa(*Database(), Cadastro().Chave(Registro()));
    conta.copia.clear();
    if (wxMessageBox(wxString::Format(L"Enviar um e-mail de teste para %s?", conta.remetente), "Testar e-mail", wxYES_NO | wxICON_QUESTION, this) != wxYES) {
        return;
    }
    ClassEmail::Enviar(conta, { conta.remetente, "Teste do ERP", wxString::Format(L"Este e-mail foi enviado pelo teste do cadastro da empresa %s.\n\n"
        L"Se ele chegou, as notas também podem ser enviadas.", conta.nome), {} }, [this](const std::function<void(void)>& tarefa) {
            FrameEspera::Esperar(this, "Enviando o e-mail...", tarefa);
        });
    wxMessageBox(wxString::Format(L"O servidor aceitou o e-mail. Veja se ele chegou em %s.", conta.remetente), "Testar e-mail", wxOK | wxICON_INFORMATION, this);
}

void FrameCadastroEmpresa::ConferirRegime(const Json& registro) const
{
    const wxString crt = TextoDoJson(registro.at(CAMPO_CRT)), regime = TextoDoJson(registro.at(CAMPO_REGIME));
    if (regime.empty()) {
        return;
    }
    const bool simples = crt == "1" || crt == "2";
    if (regime == "1" ? !simples : crt != "3") { // NT 2026.005, tpRegimeIBSCBS
        throw CampoException(regime == "1" ? L"O regime híbrido do IBS e da CBS é só da empresa do Simples Nacional." :
            L"A opção pelo Simples pendente é só da empresa do Regime Normal.", CAMPO_REGIME.to_string());
    }
}

void FrameCadastroEmpresa::ConferirListas(Json& registro) const
{
    std::set<std::pair<wxString, wxString>> meses;
    for (Json& item : registro.at(LISTA_SIMPLES)) {
        const wxString mes = TextoDoJson(item.at("competencia")).Left(7); // "2027-03"
        if (mes.empty()) {
            continue; // quem avisa e o campo requerido
        }
        item["competencia"] = (mes + "-01").utf8_string();
        if (!meses.insert({ mes, TextoDoJson(item.at("ativ_sn")) }).second) {
            throw CampoException(wxString::Format(L"Os percentuais do Simples de %s estão repetidos para a mesma atividade.",
                mes.Mid(5) + "/" + mes.Left(4)), LISTA_SIMPLES.to_string());
        }
        try {
            ConferirPercentuais(item, { { "/aliq_cred_icms", L"Crédito de ICMS" }, { "/aliq_ibs", "IBS" }, { "/aliq_cbs", "CBS" } });
        }
        catch (const CampoException& e) {
            throw CampoException(e.Mensagem(), LISTA_SIMPLES.to_string());
        }
    }
    std::set<wxString> estados;
    for (Json& item : registro.at(LISTA_IE_ST)) {
        const wxString uf = TextoDoJson(item.at("uf"));
        item["ie"] = AcertarInscricao(item.at("ie"), 2, 14, wxString::Format(L"Inscrição de ST em %s", uf), LISTA_IE_ST.to_string());
        if (!uf.empty() && !estados.insert(uf).second) {
            throw CampoException(wxString::Format(L"A inscrição de ST em %s está repetida.", uf), LISTA_IE_ST.to_string());
        }
    }
}
