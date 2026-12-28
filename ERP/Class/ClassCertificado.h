#pragma once

#include <wx/datetime.h>
#include <wx/string.h>
#include <memory>
#include <string>

// Certificado digital A1 (PFX) da empresa, para assinar a nota e se identificar na Sefaz. A chave privada so
// existe na memoria, enquanto o objeto existir, e nem ela nem a senha podem ir para o log ou para mensagens.
//
// Quem abre e assina e a OpenSSL, tambem no Windows: a criptografia dele so usa o certificado na conexao com a Sefaz
// se a chave for gravada no disco.
class ClassCertificado
{
public:
    // Conteudo do arquivo em hexadecimal, como no registro da empresa. Lanca ERPException se a senha nao for
    // dele, ou se ele nao tiver a chave privada.
    ClassCertificado(const wxString& pfx, const wxString& senha);
    ~ClassCertificado(void);
    ClassCertificado(const ClassCertificado&) = delete;
    ClassCertificado& operator=(const ClassCertificado&) = delete;

    const wxString& Nome(void) const { return nome; } // de quem ele e, como "EMPRESA LTDA:12345678000195"
    const wxString& CNPJ(void) const { return cnpj; } // vazio se ele nao disser
    const wxDateTime& Fim(void) const { return fim; }
    // Lanca ERPException se estiver vencido, ou se ainda nao vale.
    void ConferirValidade(void) const;

    // Assinatura RSA com SHA-1, a que a NF-e usa, em Base64.
    std::string Assinar(const std::string& texto) const;
    const std::string& Base64(void) const { return base64; } // o certificado, sem a chave, para o XML

    // Para a conexao com a Sefaz, que tambem pede o certificado.
    const std::string& PFX(void) const { return pfx; }
    std::string Senha(void) const { return senha.utf8_string(); }

    static std::string ResumoSHA1(const std::string& texto); // em Base64

private:
    struct Chave;

    std::string pfx;
    wxString senha;
    std::unique_ptr<Chave> chave;
    std::string base64;
    wxString nome;
    wxString cnpj;
    wxDateTime inicio;
    wxDateTime fim;

    void LerDados(const std::string& der);
};
