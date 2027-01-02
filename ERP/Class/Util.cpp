#include "Util.h"
#include <wx/utils.h>
#include <wx/regex.h>
#include <wx/log.h>
#include <nlohmann/json.hpp>
#include <wx/wx.h>
#include <wx/clipbrd.h>
#include <wx/combo.h>
#include <wx/ffile.h>
#include <wx/file.h>
#include <wx/filename.h>
#include <wx/grid.h>
#include <wx/stdpaths.h>
#include <algorithm>
#include <functional>
#include <memory>
#ifdef __WXMSW__
#include <bcrypt.h>
#include <dpapi.h>
#include <commctrl.h>

#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "crypt32.lib")
#else
#include <cerrno>
#include <fcntl.h>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <sys/stat.h>
#include <unistd.h>

using BYTE = unsigned char;
#endif

wxString PastaPrograma(void)
{
    return wxFileName(wxStandardPaths::Get().GetExecutablePath()).GetPath();
}

void AbrirManual(const wxString& secao)
{
    wxFileName manual(PastaPrograma(), "manual.html");
    manual.AppendDir("manual");
    if (!manual.FileExists()) {
        throw ERPException(wxString::Format(L"O manual não foi encontrado em \"%s\".", manual.GetFullPath()));
    }
    wxString endereco = wxFileName::FileNameToURL(manual);
    static const wxRegEx valido("^[A-Za-z0-9_.-]+$");
    if (valido.Matches(secao)) {
        endereco += "#" + secao;
    }
#ifdef __WXMSW__
    // O Windows descarta a secao ao abrir um arquivo: abre uma pagina que leva ate ela.
    endereco.Replace("&", "&amp;");
    const wxFileName pagina(wxFileName::GetTempDir(), "erp-ajuda.html");
    wxLogNull sem_log; // a falha vira a mensagem abaixo
    wxFFile arquivo(pagina.GetFullPath(), "wb");
    if (!arquivo.IsOpened() || !arquivo.Write("<!DOCTYPE html><meta charset=\"utf-8\"><title>Manual do ERP</title>"
        "<meta http-equiv=\"refresh\" content=\"0; url=" + endereco + "\"><a href=\"" + endereco + "\">Abrir o manual</a>") ||
        !arquivo.Close()) {
        throw ERPException(wxString::Format(L"Não foi possível gravar \"%s\" para abrir o manual.", pagina.GetFullPath()));
    }
    endereco = wxFileName::FileNameToURL(pagina);
#endif
    if (!wxLaunchDefaultBrowser(endereco)) {
        throw ERPException(L"Não foi possível abrir o navegador para mostrar o manual.");
    }
}

void SublinharAtalhos(wxWindow* janela)
{
#ifdef __WXMSW__
    ::SendMessage(janela->GetHandle(), WM_CHANGEUISTATE, MAKEWPARAM(UIS_CLEAR, UISF_HIDEACCEL), 0);
#endif
}

wxString TextoDoBanco(const char* valor, size_t tamanho)
{
    wxString texto = wxString::FromUTF8(valor, tamanho);
    if (texto.empty() && tamanho > 0) {
        texto = wxString(valor, wxConvISO8859_1, tamanho);
    }
    return texto;
}

namespace {
    wxString ParaHex(const BYTE* dados, size_t tamanho)
    {
        static const char DIGITOS[] = "0123456789abcdef";
        std::string hex;
        hex.reserve(tamanho * 2);
        for (size_t i = 0; i < tamanho; i++) {
            hex += DIGITOS[dados[i] >> 4];
            hex += DIGITOS[dados[i] & 15];
        }
        return wxString::FromAscii(hex.data(), hex.size());
    }

    // Lanca ERPException se o texto nao for hexadecimal.
    std::vector<BYTE> DeHex(const wxString& hex)
    {
        std::vector<BYTE> dados;
        for (size_t i = 0; i < hex.length(); i += 2) {
            unsigned long valor;
            if (!hex.Mid(i, 2).ToULong(&valor, 16)) {
                throw ERPException(L"O conteúdo gravado no banco está em um formato inválido.");
            }
            dados.push_back(static_cast<BYTE>(valor));
        }
        return dados;
    }

    std::vector<BYTE> DerivarSenha(const wxString& senha, std::vector<BYTE> salt, unsigned long iteracoes)
    {
        const auto utf8 = senha.utf8_str();
        std::vector<BYTE> chave(32);
#ifdef __WXMSW__
        if (BCryptDeriveKeyPBKDF2(BCRYPT_HMAC_SHA256_ALG_HANDLE,
                reinterpret_cast<PUCHAR>(const_cast<char*>(utf8.data())), static_cast<ULONG>(utf8.length()),
                salt.data(), static_cast<ULONG>(salt.size()), iteracoes,
                chave.data(), static_cast<ULONG>(chave.size()), 0) != 0) {
#else
        if (PKCS5_PBKDF2_HMAC(utf8.data(), static_cast<int>(utf8.length()),
                salt.data(), static_cast<int>(salt.size()), static_cast<int>(iteracoes), EVP_sha256(),
                static_cast<int>(chave.size()), chave.data()) != 1) {
#endif
            throw ERPException(L"Não foi possível calcular o hash da senha.");
        }
        return chave;
    }

    // Devolve false se o sistema nao conseguir sortear.
    bool Sortear(BYTE* dados, size_t tamanho)
    {
#ifdef __WXMSW__
        return BCryptGenRandom(nullptr, dados, static_cast<ULONG>(tamanho), BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0;
#else
        return RAND_bytes(dados, static_cast<int>(tamanho)) == 1;
#endif
    }
}

static const size_t TAMANHO_CHAVE = 32, TAMANHO_NONCE = 12, TAMANHO_TAG = 16;

#ifdef __WXMSW__

wxString Proteger(const wxString& texto)
{
    if (texto.empty()) {
        return wxEmptyString;
    }
    const auto utf8 = texto.utf8_str();
    DATA_BLOB entrada = { static_cast<DWORD>(utf8.length()),
        reinterpret_cast<BYTE*>(const_cast<char*>(utf8.data())) };
    DATA_BLOB saida = {};
    if (!CryptProtectData(&entrada, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &saida)) {
        throw ERPException(L"Não foi possível criptografar a senha.");
    }
    const wxString protegido = ParaHex(saida.pbData, saida.cbData);
    LocalFree(saida.pbData);
    return protegido;
}

wxString Desproteger(const wxString& protegido)
{
    if (protegido.empty()) {
        return wxEmptyString;
    }
    std::vector<BYTE> dados = DeHex(protegido);
    DATA_BLOB entrada = { static_cast<DWORD>(dados.size()), dados.data() };
    DATA_BLOB saida = {};
    if (!CryptUnprotectData(&entrada, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &saida)) {
        throw ERPException(L"Não foi possível ler a senha gravada.");
    }
    const wxString texto = wxString::FromUTF8(reinterpret_cast<const char*>(saida.pbData), saida.cbData);
    SecureZeroMemory(saida.pbData, saida.cbData);
    LocalFree(saida.pbData);
    return texto;
}

#endif

// Trocar a chave impede de ler o que ja foi gravado.
static const BYTE CHAVE_CIFRA[] = {
    0x22, 0x0f, 0xd8, 0x06, 0x56, 0xb6, 0xd5, 0xb2, 0x7f, 0x7c, 0x0b, 0xa1, 0xd9, 0x90, 0xfe, 0x71,
    0x4b, 0xe0, 0x6c, 0xe0, 0x43, 0x14, 0x88, 0xf7, 0x0a, 0xe4, 0x76, 0xbe, 0xf0, 0xde, 0xcb, 0x69
};
static const wxString PREFIXO_CIFRA = "aes1$"; // depois vem nonce, tag e texto cifrado, em hexadecimal

#ifdef __WXMSW__

// AES-256-GCM: a tag acusa um texto alterado.
static std::vector<BYTE> AplicarCifra(const BYTE* segredo, bool cifrar, std::vector<BYTE> entrada, BYTE* nonce, BYTE* tag)
{
    BCRYPT_KEY_HANDLE chave = nullptr;
    if (BCryptGenerateSymmetricKey(BCRYPT_AES_GCM_ALG_HANDLE, &chave, nullptr, 0,
            const_cast<PUCHAR>(segredo), TAMANHO_CHAVE, 0) != 0) {
        throw ERPException(L"Não foi possível criptografar a senha.");
    }
    const std::unique_ptr<void, decltype(&BCryptDestroyKey)> guarda(chave, &BCryptDestroyKey);
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO modo;
    BCRYPT_INIT_AUTH_MODE_INFO(modo);
    modo.pbNonce = nonce;
    modo.cbNonce = TAMANHO_NONCE;
    modo.pbTag = tag;
    modo.cbTag = TAMANHO_TAG;
    std::vector<BYTE> saida(entrada.size());
    ULONG tamanho = 0;
    const NTSTATUS retorno = (cifrar ? BCryptEncrypt : BCryptDecrypt)(chave, entrada.data(), static_cast<ULONG>(entrada.size()),
        &modo, nullptr, 0, saida.data(), static_cast<ULONG>(saida.size()), &tamanho, 0);
    if (retorno != 0) {
        throw ERPException(cifrar ? L"Não foi possível criptografar a senha." : L"Não foi possível ler a senha gravada.");
    }
    return saida;
}

#else

// AES-256-GCM: a tag acusa um texto alterado. O resultado e igual ao do Windows.
static std::vector<BYTE> AplicarCifra(const BYTE* segredo, bool cifrar, std::vector<BYTE> entrada, BYTE* nonce, BYTE* tag)
{
    const std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)> contexto(EVP_CIPHER_CTX_new(), &EVP_CIPHER_CTX_free);
    EVP_CIPHER_CTX* ctx = contexto.get();
    std::vector<BYTE> saida(entrada.size());
    int tamanho = 0, resto = 0;
    BYTE fim[EVP_MAX_BLOCK_LENGTH]; // o GCM nao acrescenta nada no fim
    const bool ok = ctx &&
        EVP_CipherInit_ex(ctx, EVP_aes_256_gcm(), nullptr, segredo, nonce, cifrar ? 1 : 0) == 1 && // o nonce padrao tem 12 bytes
        EVP_CipherUpdate(ctx, saida.data(), &tamanho, entrada.data(), static_cast<int>(entrada.size())) == 1 &&
        (cifrar || EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, TAMANHO_TAG, tag) == 1) &&
        EVP_CipherFinal_ex(ctx, fim, &resto) == 1 &&
        (!cifrar || EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_GET_TAG, TAMANHO_TAG, tag) == 1);
    if (!ok) {
        throw ERPException(cifrar ? L"Não foi possível criptografar a senha." : L"Não foi possível ler a senha gravada.");
    }
    return saida;
}

// Chave deste usuario, em ~/.config/miliogo-erp/chave, criada na primeira vez. Sem ela, as
// senhas salvas precisam ser digitadas de novo.
static std::vector<BYTE> ChaveDoUsuario(void)
{
    wxString config;
    if (!wxGetEnv("XDG_CONFIG_HOME", &config) || !wxIsAbsolutePath(config)) {
        config = wxFileName::GetHomeDir() + "/.config";
    }
    const wxString pasta = config + "/miliogo-erp", arquivo = pasta + "/chave";
    wxLogNull sem_log; // a falha vira exception
    if (!wxFileName::Mkdir(pasta, wxS_IRUSR | wxS_IWUSR | wxS_IXUSR, wxPATH_MKDIR_FULL)) {
        throw ERPException(wxString::Format(L"Não foi possível criar a pasta \"%s\".", pasta));
    }

    std::vector<BYTE> chave(TAMANHO_CHAVE);
    const int novo = open(arquivo.fn_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, S_IRUSR | S_IWUSR);
    if (novo >= 0) {
        wxFile saida(novo);
        if (!Sortear(chave.data(), chave.size()) || saida.Write(chave.data(), chave.size()) != chave.size() || !saida.Close()) {
            unlink(arquivo.fn_str()); // incompleta, nao serviria nas proximas vezes
            throw ERPException(wxString::Format(L"Não foi possível gravar \"%s\".", arquivo));
        }
        return chave;
    }
    wxFile entrada;
    if (errno != EEXIST || !entrada.Open(arquivo) || entrada.Length() != static_cast<wxFileOffset>(chave.size()) ||
        entrada.Read(chave.data(), chave.size()) != static_cast<ssize_t>(chave.size())) {
        throw ERPException(wxString::Format(L"Não foi possível ler a chave das senhas em \"%s\".", arquivo));
    }
    return chave;
}

wxString Proteger(const wxString& texto)
{
    if (texto.empty()) {
        return wxEmptyString;
    }
    std::vector<BYTE> cabecalho(TAMANHO_NONCE + TAMANHO_TAG);
    if (!Sortear(cabecalho.data(), TAMANHO_NONCE)) {
        throw ERPException(L"Não foi possível criptografar a senha.");
    }
    const std::string utf8 = texto.utf8_string();
    const std::vector<BYTE> cifrado = AplicarCifra(ChaveDoUsuario().data(), true,
        std::vector<BYTE>(utf8.begin(), utf8.end()), cabecalho.data(), cabecalho.data() + TAMANHO_NONCE);
    return ParaHex(cabecalho.data(), cabecalho.size()) + ParaHex(cifrado.data(), cifrado.size());
}

wxString Desproteger(const wxString& protegido)
{
    if (protegido.empty()) {
        return wxEmptyString;
    }
    std::vector<BYTE> dados = DeHex(protegido);
    if (dados.size() <= TAMANHO_NONCE + TAMANHO_TAG) {
        throw ERPException(L"Senha gravada em formato inválido.");
    }
    std::vector<BYTE> aberto = AplicarCifra(ChaveDoUsuario().data(), false,
        std::vector<BYTE>(dados.begin() + TAMANHO_NONCE + TAMANHO_TAG, dados.end()), dados.data(), dados.data() + TAMANHO_NONCE);
    const wxString texto = wxString::FromUTF8(reinterpret_cast<const char*>(aberto.data()), aberto.size());
    OPENSSL_cleanse(aberto.data(), aberto.size());
    return texto;
}

#endif

wxString Cifrar(const wxString& texto)
{
    if (texto.empty()) {
        return wxEmptyString;
    }
    std::vector<BYTE> cabecalho(TAMANHO_NONCE + TAMANHO_TAG);
    if (!Sortear(cabecalho.data(), TAMANHO_NONCE)) {
        throw ERPException(L"Não foi possível criptografar a senha.");
    }
    const std::string utf8 = texto.utf8_string();
    const std::vector<BYTE> cifrado = AplicarCifra(CHAVE_CIFRA, true, std::vector<BYTE>(utf8.begin(), utf8.end()),
        cabecalho.data(), cabecalho.data() + TAMANHO_NONCE);
    return PREFIXO_CIFRA + ParaHex(cabecalho.data(), cabecalho.size()) + ParaHex(cifrado.data(), cifrado.size());
}

wxString Decifrar(const wxString& cifrado)
{
    if (cifrado.empty()) {
        return wxEmptyString;
    }
    wxString hex;
    std::vector<BYTE> dados;
    if (cifrado.StartsWith(PREFIXO_CIFRA, &hex)) {
        dados = DeHex(hex);
    }
    if (dados.size() <= TAMANHO_NONCE + TAMANHO_TAG) {
        throw ERPException(L"Senha gravada em formato inválido.");
    }
    const std::vector<BYTE> texto = AplicarCifra(CHAVE_CIFRA, false,
        std::vector<BYTE>(dados.begin() + TAMANHO_NONCE + TAMANHO_TAG, dados.end()), dados.data(), dados.data() + TAMANHO_NONCE);
    return wxString::FromUTF8(reinterpret_cast<const char*>(texto.data()), texto.size());
}

wxString LerArquivoHex(const wxString& arquivo, size_t maximo)
{
    wxLogNull sem_log; // a falha vira exception
    wxFile entrada(arquivo);
    const wxFileOffset tamanho = entrada.IsOpened() ? entrada.Length() : wxInvalidOffset;
    if (tamanho == 0) {
        throw ERPException(wxString::Format(L"O arquivo \"%s\" está vazio.", arquivo));
    }
    if (tamanho > static_cast<wxFileOffset>(maximo)) {
        throw ERPException(wxString::Format(L"O arquivo \"%s\" é grande demais. O máximo é de %d KB.",
            arquivo, static_cast<int>(maximo / 1024)));
    }
    std::vector<BYTE> dados(tamanho > 0 ? static_cast<size_t>(tamanho) : 0);
    if (dados.empty() || entrada.Read(dados.data(), dados.size()) != static_cast<ssize_t>(dados.size())) {
        throw ERPException(wxString::Format(L"Não foi possível ler \"%s\".", arquivo));
    }
    return ParaHex(dados.data(), dados.size());
}

wxString ParaHexadecimal(const std::string& conteudo)
{
    return ParaHex(reinterpret_cast<const BYTE*>(conteudo.data()), conteudo.size());
}

std::string DeHexadecimal(const wxString& texto)
{
    const std::vector<BYTE> dados = DeHex(texto);
    return std::string(dados.begin(), dados.end());
}

wxString HashArquivo(const std::string& conteudo)
{
    std::vector<BYTE> hash(32);
#ifdef __WXMSW__
    if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, reinterpret_cast<PUCHAR>(const_cast<char*>(conteudo.data())),
            static_cast<ULONG>(conteudo.size()), hash.data(), static_cast<ULONG>(hash.size())) != 0) {
#else
    if (EVP_Digest(conteudo.data(), conteudo.size(), hash.data(), nullptr, EVP_sha256(), nullptr) != 1) {
#endif
        throw ERPException(L"Não foi possível calcular o hash do arquivo.");
    }
    return ParaHex(hash.data(), hash.size());
}

// Formato: pbkdf2$iteracoes$salt$hash
wxString GerarHashSenha(const wxString& senha)
{
    const unsigned long iteracoes = 600000;
    std::vector<BYTE> salt(16);
    if (!Sortear(salt.data(), salt.size())) {
        throw ERPException(L"Não foi possível gerar o hash da senha.");
    }
    const std::vector<BYTE> chave = DerivarSenha(senha, salt, iteracoes);
    return wxString::Format("pbkdf2$%lu$", iteracoes) +
        ParaHex(salt.data(), salt.size()) + "$" + ParaHex(chave.data(), chave.size());
}

bool ConferirSenha(const wxString& senha, const wxString& hash)
{
    const wxArrayString partes = wxSplit(hash, '$', 0);
    unsigned long iteracoes;
    if (partes.size() != 4 || partes[0] != "pbkdf2" || !partes[1].ToULong(&iteracoes) || iteracoes == 0) {
        throw ERPException(L"Senha gravada em formato inválido.");
    }
    const std::vector<BYTE> esperada = DeHex(partes[3]);
    const std::vector<BYTE> chave = DerivarSenha(senha, DeHex(partes[2]), iteracoes);
    if (chave.size() != esperada.size()) {
        return false;
    }
    // Compara tudo sempre, para o tempo nao revelar onde esta a diferenca.
    BYTE diferenca = 0;
    for (size_t i = 0; i < chave.size(); i++) {
        diferenca |= chave[i] ^ esperada[i];
    }
    return diferenca == 0;
}

wxString SemAcentos(const wxString& texto)
{
    static const std::wstring COM = L"áàâãäéèêëíìîïóòôõöúùûüçñý";
    static const std::wstring SEM = L"aaaaaeeeeiiiiooooouuuucny";
    std::wstring letras = texto.Lower().ToStdWstring();
    for (wchar_t& letra : letras) {
        const size_t i = letra < 128 ? std::wstring::npos : COM.find(letra);
        if (i != std::wstring::npos) {
            letra = SEM[i];
        }
    }
    return letras;
}

void CopiarTexto(const wxString& texto)
{
    wxLogNull sem_log; // a falha e mostrada por quem chamou
    // Outro programa pode estar usando a area de transferencia: tenta por ate 1 segundo.
    for (int tentativa = 0; tentativa < 20; tentativa++) {
        if (tentativa > 0) {
            wxMilliSleep(50);
        }
        auto dados = std::make_unique<wxTextDataObject>(texto);
        const bool ok = wxTheClipboard->Open() && wxTheClipboard->SetData(dados.get());
        wxTheClipboard->Close();
        if (ok) {
            dados.release(); // agora pertence a area de transferencia
            return;
        }
    }
    throw ERPException(L"Não foi possível usar a área de transferência. Outro programa pode estar usando-a.");
}

void SalvarTexto(const wxString& arquivo, const wxString& texto)
{
    wxLogNull sem_log; // a falha e mostrada por quem chamou
    wxFFile saida(arquivo, "w"); // modo texto: grava as quebras como CRLF
    if (!saida.IsOpened() || !saida.Write(texto, wxConvUTF8) || !saida.Close()) {
        throw ERPException(wxString::Format(L"Não foi possível gravar o arquivo \"%s\".", arquivo));
    }
}

void SalvarArquivo(const wxString& arquivo, const std::string& conteudo)
{
    wxLogNull sem_log; // a falha e mostrada por quem chamou
    wxFFile saida(arquivo, "wb");
    if (!saida.IsOpened() || saida.Write(conteudo.data(), conteudo.size()) != conteudo.size() || !saida.Close()) {
        throw ERPException(wxString::Format(L"Não foi possível gravar o arquivo \"%s\".", arquivo));
    }
}

nlohmann::ordered_json LerJson(const wxString& arquivo)
{
    wxLogNull sem_log; // a falha e mostrada por quem chamou
    wxFFile entrada(arquivo, "rb");
    if (!entrada.IsOpened()) {
        throw ERPException(wxString::Format(L"Não foi possível abrir o arquivo \"%s\".", arquivo));
    }
    std::string conteudo(static_cast<size_t>(entrada.Length()), '\0');
    if (entrada.Read(&conteudo[0], conteudo.size()) != conteudo.size()) {
        throw ERPException(wxString::Format(L"Não foi possível ler o arquivo \"%s\".", arquivo));
    }
    try {
        return nlohmann::ordered_json::parse(conteudo);
    }
    catch (const nlohmann::json::exception& e) {
        throw ERPException(wxString::Format(L"O arquivo \"%s\" não é um JSON válido em UTF-8.\n\n%s",
            arquivo, TextoDoBanco(e.what(), std::char_traits<char>::length(e.what())))); // pode citar bytes invalidos
    }
}

wxString EscaparLike(wxString texto)
{
    texto.Replace("!", "!!");
    texto.Replace("%", "!%");
    texto.Replace("_", "!_");
    return texto;
}

wxString TextoDoJson(const nlohmann::ordered_json& valor)
{
    if (valor.is_null()) {
        return wxEmptyString;
    }
    if (valor.is_boolean()) {
        return valor.get<bool>() ? L"Sim" : L"Não";
    }
    return wxString::FromUTF8(valor.is_string() ? valor.get<std::string>() : valor.dump());
}

void GravarJson(const wxString& arquivo, const nlohmann::ordered_json& dados)
{
    wxLogNull sem_log; // a falha e mostrada por quem chamou
    const std::string conteudo = dados.dump(4) + "\n";
    wxTempFile saida; // so troca o arquivo original no Commit()
    if (!saida.Open(arquivo) || !saida.Write(conteudo.data(), conteudo.size()) || !saida.Commit()) {
        throw ERPException(wxString::Format(L"Não foi possível gravar o arquivo \"%s\".", arquivo));
    }
}

void DataSetToGrid(const DataSet& dataset, wxGrid* grid)
{
    wxGridUpdateLocker bloqueio(grid);
    grid->ClearSelection();
    if (grid->GetNumberRows() > 0) {
        grid->DeleteRows(0, grid->GetNumberRows());
    }
    if (grid->GetNumberCols() > 0) {
        grid->DeleteCols(0, grid->GetNumberCols());
    }

    if (!dataset.TemResultado()) {
        grid->AppendCols(1);
        grid->AppendRows(1);
        grid->SetColLabelValue(0, "registros afetados");
        grid->SetCellValue(0, 0, wxString::Format("%lld", dataset.linhas_afetadas));
    }
    else {
        const int cols = static_cast<int>(dataset.colunas.size());
        const int rows = static_cast<int>(dataset.linhas.size());
        grid->AppendCols(cols);
        grid->AppendRows(rows);
        for (int col = 0; col < cols; col++) {
            const auto& coluna = dataset.colunas[col];
            grid->SetColLabelValue(col, coluna.titulo.empty() ? coluna.nome : coluna.titulo);

            wxGridCellAttr* attr = new wxGridCellAttr();
            attr->SetAlignment(coluna.numerica ? wxALIGN_RIGHT : wxALIGN_LEFT, wxALIGN_CENTER_VERTICAL);
            grid->SetColAttr(col, attr);
        }
        for (int row = 0; row < rows; row++) {
            for (int col = 0; col < cols; col++) {
                grid->SetCellValue(row, col, dataset.linhas[row][col]);
            }
        }
    }
    grid->AutoSizeColumns(false);
}

std::vector<int> GridRightCols(wxGrid* grid)
{
    std::vector<int> right_cols;
    if (grid->GetNumberRows() > 0) {
        for (int col = 0; col < grid->GetNumberCols(); col++) {
            int horizontal, vertical;
            grid->GetCellAlignment(0, col, &horizontal, &vertical);
            if (horizontal == wxALIGN_RIGHT) {
                right_cols.push_back(col);
            }
        }
    }
    return right_cols;
}

std::vector<int> GridColunasVisiveis(wxGrid* grid)
{
    std::vector<int> colunas;
    for (int posicao = 0; posicao < grid->GetNumberCols(); posicao++) {
        const int col = grid->GetColAt(posicao);
        if (grid->IsColShown(col)) {
            colunas.push_back(col);
        }
    }
    return colunas;
}

// Linhas para exportar: as selecionadas ou, sem selecao, todas.
static std::vector<int> LinhasDoGrid(wxGrid* grid)
{
    std::vector<int> linhas;
    const bool todas = !grid->IsSelection();
    for (int row = 0; row < grid->GetNumberRows(); ++row) {
        bool usar = todas;
        for (int col = 0; col < grid->GetNumberCols() && !usar; ++col) {
            usar = grid->IsInSelection(row, col);
        }
        if (usar) {
            linhas.push_back(row);
        }
    }
    return linhas;
}

// Quebra de linha ou tabulacao dentro da celula desmontaria a tabela.
static wxString EmUmaLinha(wxString valor)
{
    valor.Replace("\r\n", " ");
    valor.Replace("\n", " ");
    valor.Replace("\r", " ");
    valor.Replace("\t", " ");
    return valor;
}

wxString GridToTabulado(wxGrid* grid)
{
    const std::vector<int> colunas = GridColunasVisiveis(grid);
    wxString texto;
    const auto incluir = [&](const std::function<wxString(int)>& valor) {
        for (size_t i = 0; i < colunas.size(); i++) {
            texto += (i > 0 ? "\t" : "") + EmUmaLinha(valor(colunas[i]));
        }
        texto += "\n";
    };
    incluir([&](int col) { return grid->GetColLabelValue(col); });
    for (int row : LinhasDoGrid(grid)) {
        incluir([&](int col) { return grid->GetCellValue(row, col); });
    }
    return texto;
}

wxString GridToPrettyTable(wxGrid* grid, bool includeHeaders,
    const std::vector<int>& right_cols, const std::vector<int>& sum_cols)
{
    if (!grid || grid->GetNumberCols() == 0) {
        return wxEmptyString;
    }

    const int cols = grid->GetNumberCols();
    const std::vector<int> colunas = GridColunasVisiveis(grid);
    const std::vector<int> linhas = LinhasDoGrid(grid);
    const auto contem = [](const std::vector<int>& lista, int col) {
        return std::find(lista.begin(), lista.end(), col) != lista.end();
    };

    std::vector<wxString> headers(cols), totais(cols);
    std::vector<size_t> widths(cols, 0);
    for (int col : colunas) {
        if (includeHeaders) {
            headers[col] = EmUmaLinha(grid->GetColLabelValue(col));
            widths[col] = headers[col].length();
        }
        double soma = 0;
        for (int row : linhas) {
            const wxString valor = grid->GetCellValue(row, col);
            widths[col] = std::max(widths[col], EmUmaLinha(valor).length());
            double numero;
            if (valor.ToCDouble(&numero)) {
                soma += numero;
            }
        }
        if (contem(sum_cols, col)) {
            totais[col] = wxString::FromCDouble(soma, 2);
            widths[col] = std::max(widths[col], totais[col].length());
        }
    }

    wxString sep = "+";
    for (int col : colunas) {
        sep += wxString('-', widths[col] + 2) + "+";
    }

    const auto makeRow = [&](const std::vector<wxString>& values) {
        wxString line = "|";
        for (int col : colunas) {
            const wxString espacos(' ', widths[col] - values[col].length());
            line += " " + (contem(right_cols, col) ? espacos + values[col] : values[col] + espacos) + " |";
        }
        return line;
    };

    wxString result = sep + "\n";
    if (includeHeaders) {
        result += makeRow(headers) + "\n" + sep + "\n";
    }
    for (int row : linhas) {
        std::vector<wxString> values(cols);
        for (int col : colunas) {
            values[col] = EmUmaLinha(grid->GetCellValue(row, col));
        }
        result += makeRow(values) + "\n";
    }
    result += sep;
    if (!sum_cols.empty()) {
        result += "\n" + makeRow(totais) + "\n" + sep;
    }
    return result + "\n";
}

bool ListaAberta(const wxWindow* foco)
{
    for (const wxWindow* janela = foco; janela && !janela->IsTopLevel(); janela = janela->GetParent()) {
        const wxComboCtrl* combo = wxDynamicCast(janela, wxComboCtrl);
        if (combo && combo->IsPopupShown()) {
            return true;
        }
#ifdef __WXMSW__
        const HWND hwnd = static_cast<HWND>(janela->GetHandle());
        if (wxDynamicCast(janela, wxChoice) && ::SendMessage(hwnd, CB_GETDROPPEDSTATE, 0, 0)) {
            return true;
        }
#endif
    }
    return false;
}

bool LerTextoNumero(const wxString& texto, TextoNumero& numero)
{
    static const wxRegEx formato("^(-?)([0-9]+)([.,]([0-9]+))?([eE]([+-]?[0-9]{1,3}))?$");
    if (!formato.Matches(texto)) {
        return false;
    }
    numero.negativo = !formato.GetMatch(texto, 1).empty();
    numero.inteiro = formato.GetMatch(texto, 2);
    numero.fracao = formato.GetMatch(texto, 4);
    const int expoente = wxAtoi(formato.GetMatch(texto, 6));
    if (expoente > 0) {
        numero.fracao.Pad(expoente, '0');
        numero.inteiro += numero.fracao.Left(expoente);
        numero.fracao = numero.fracao.Mid(expoente);
    }
    else if (expoente < 0) {
        numero.inteiro.Pad(-expoente, '0', false);
        numero.fracao = numero.inteiro.Right(-expoente) + numero.fracao;
        numero.inteiro.RemoveLast(-expoente);
    }
    while (numero.inteiro.length() > 1 && numero.inteiro.StartsWith("0")) {
        numero.inteiro.erase(0, 1);
    }
    while (numero.fracao.EndsWith("0")) {
        numero.fracao.RemoveLast();
    }
    if (numero.inteiro.empty()) {
        numero.inteiro = "0";
    }
    return true;
}

// Deixa o numero com esta quantidade de casas, so para mostrar.
static void Arredondar(TextoNumero& numero, int casas)
{
    const bool sobe = static_cast<int>(numero.fracao.length()) > casas && numero.fracao[casas] >= '5';
    std::string digitos = (numero.inteiro + numero.fracao.Left(casas)).ToStdString();
    digitos.append(casas - std::min(casas, static_cast<int>(numero.fracao.length())), '0');
    if (sobe) {
        size_t i = digitos.size();
        while (i > 0 && digitos[i - 1] == '9') {
            digitos[--i] = '0';
        }
        if (i > 0) {
            digitos[i - 1]++;
        }
        else {
            digitos.insert(0, "1");
        }
    }
    if (digitos.find_first_not_of('0') == std::string::npos) {
        numero.negativo = false;
    }
    numero.inteiro = digitos.substr(0, digitos.size() - casas);
    numero.fracao = digitos.substr(digitos.size() - casas);
}

wxString FormatarNumero(const wxString& texto, int casas)
{
    TextoNumero numero;
    if (!LerTextoNumero(texto, numero)) {
        return texto;
    }
    if (casas > 0) {
        Arredondar(numero, casas);
    }
    return numero.Texto(",");
}
