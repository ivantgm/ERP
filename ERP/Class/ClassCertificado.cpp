#include "ClassCertificado.h"
#include "ClassException.h"
#include "Util.h"
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/pkcs12.h>
#include <openssl/provider.h>
#include <openssl/x509.h>
#include <wx/base64.h>
#include <algorithm>
#include <ctime>
#include <vector>

static std::string EmBase64(const void* dados, size_t tamanho)
{
    return wxBase64Encode(dados, tamanho).utf8_string();
}

static ERPException NaoAbriu(void)
{
    return ERPException(L"Não foi possível abrir o certificado digital. Confira se a senha é a dele e se o arquivo é um PFX com a chave privada, do tipo A1.");
}

struct ClassCertificado::Chave
{
    std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> privada{ nullptr, &EVP_PKEY_free };
    std::unique_ptr<X509, decltype(&X509_free)> certificado{ nullptr, &X509_free };
};

static wxDateTime Data(const ASN1_TIME* data)
{
    tm utc = {};
    if (ASN1_TIME_to_tm(data, &utc) != 1) {
        return wxDateTime();
    }
    return wxDateTime(utc).FromTimezone(wxDateTime::UTC);
}

static std::string SHA1(const std::string& texto)
{
    std::string resumo(20, '\0');
    if (EVP_Digest(texto.data(), texto.size(), reinterpret_cast<unsigned char*>(&resumo[0]), nullptr, EVP_sha1(), nullptr) != 1) {
        throw ERPException(L"Não foi possível calcular o resumo SHA-1 da nota.");
    }
    return resumo;
}

// Muitos certificados ainda vem com a cifra antiga, que a OpenSSL 3 so abre com o modulo "legacy". Ele fica carregado,
// porque a conexao com a Sefaz tambem abre o arquivo.
static bool CarregarCifrasAntigas(void)
{
#ifdef __WXMSW__
    OSSL_PROVIDER_set_default_search_path(nullptr, PastaPrograma().mb_str(wxConvLocal)); // onde fica a legacy.dll
#endif
    return OSSL_PROVIDER_try_load(nullptr, "legacy", 1) && OSSL_PROVIDER_try_load(nullptr, "default", 1);
}

ClassCertificado::ClassCertificado(const wxString& pfx, const wxString& senha)
    : pfx(DeHexadecimal(pfx)), senha(senha), chave(std::make_unique<Chave>())
{
    static const bool cifras_antigas = CarregarCifrasAntigas();
    static_cast<void>(cifras_antigas);
    const std::unique_ptr<BIO, decltype(&BIO_free)> entrada(BIO_new_mem_buf(this->pfx.data(), static_cast<int>(this->pfx.size())), &BIO_free);
    const std::unique_ptr<PKCS12, decltype(&PKCS12_free)> arquivo(d2i_PKCS12_bio(entrada.get(), nullptr), &PKCS12_free);
    EVP_PKEY* privada = nullptr;
    X509* certificado = nullptr;
    const bool abriu = arquivo && PKCS12_parse(arquivo.get(), senha.utf8_str(), &privada, &certificado, nullptr) == 1;
    chave->privada.reset(privada);
    chave->certificado.reset(certificado);
    ERR_clear_error();
    if (!abriu || !privada || !certificado) {
        throw NaoAbriu();
    }

    inicio = Data(X509_get0_notBefore(certificado));
    fim = Data(X509_get0_notAfter(certificado));
    const X509_NAME* dono = X509_get_subject_name(certificado);
    const int posicao = X509_NAME_get_index_by_NID(dono, NID_commonName, -1);
    if (posicao >= 0) {
        unsigned char* texto = nullptr;
        const int tamanho = ASN1_STRING_to_UTF8(&texto, X509_NAME_ENTRY_get_data(X509_NAME_get_entry(dono, posicao)));
        if (tamanho >= 0) {
            nome = wxString::FromUTF8(reinterpret_cast<const char*>(texto), tamanho);
            OPENSSL_free(texto);
        }
    }
    std::string der(static_cast<size_t>(std::max(0, i2d_X509(certificado, nullptr))), '\0');
    unsigned char* saida = reinterpret_cast<unsigned char*>(&der[0]);
    i2d_X509(certificado, &saida);
    LerDados(der);
}

std::string ClassCertificado::Assinar(const std::string& texto) const
{
    const std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> contexto(EVP_MD_CTX_new(), &EVP_MD_CTX_free);
    size_t tamanho = 0;
    if (contexto && EVP_DigestSignInit(contexto.get(), nullptr, EVP_sha1(), nullptr, chave->privada.get()) == 1 &&
        EVP_DigestSignUpdate(contexto.get(), texto.data(), texto.size()) == 1 &&
        EVP_DigestSignFinal(contexto.get(), nullptr, &tamanho) == 1) {
        std::vector<unsigned char> assinatura(tamanho);
        if (EVP_DigestSignFinal(contexto.get(), assinatura.data(), &tamanho) == 1) {
            return EmBase64(assinatura.data(), tamanho);
        }
    }
    ERR_clear_error();
    throw ERPException(L"Não foi possível assinar a nota com o certificado digital da empresa.");
}

ClassCertificado::~ClassCertificado(void) = default;

std::string ClassCertificado::ResumoSHA1(const std::string& texto)
{
    const std::string resumo = SHA1(texto);
    return EmBase64(resumo.data(), resumo.size());
}

static bool EhCNPJ(const wxString& texto)
{
    return texto.length() == 14 && std::all_of(texto.begin(), texto.end(), [](const wxUniChar letra) {
        return (letra >= '0' && letra <= '9') || (letra >= 'A' && letra <= 'Z');
    });
}

void ClassCertificado::LerDados(const std::string& der)
{
    base64 = EmBase64(der.data(), der.size());
    // A ICP-Brasil poe o CNPJ em um campo proprio, o 2.16.76.1.3.3. Depois do codigo dele vem o [0], com o tamanho, e
    // o texto, com o tipo e o tamanho.
    static const std::string CODIGO("\x06\x05\x60\x4C\x01\x03\x03", 7);
    const size_t achado = der.find(CODIGO);
    if (achado != std::string::npos) {
        const wxString texto = wxString::FromAscii(der.substr(achado + CODIGO.length() + 4, 14).c_str());
        cnpj = EhCNPJ(texto) ? texto : wxString();
    }
    if (cnpj.empty() && nome.Contains(":")) {
        const wxString texto = nome.AfterLast(':').Strip(wxString::both);
        cnpj = EhCNPJ(texto) ? texto : wxString();
    }
}

void ClassCertificado::ConferirValidade(void) const
{
    const wxDateTime agora = wxDateTime::Now();
    if (fim.IsValid() && fim < agora) {
        throw ERPException(wxString::Format(L"O certificado digital venceu em %s. Ponha o novo na aba Emissão de notas do cadastro da empresa.",
            fim.Format("%d/%m/%Y")));
    }
    if (inicio.IsValid() && inicio > agora) {
        throw ERPException(wxString::Format(L"O certificado digital só vale a partir de %s. Confira a data deste computador.",
            inicio.Format("%d/%m/%Y")));
    }
}
