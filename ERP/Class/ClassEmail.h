#pragma once

#include "ClassDatabase.h"
#include <functional>
#include <string>
#include <vector>

// Envio de e-mail pela conta da empresa (aba Envio de e-mail do cadastro dela), por SMTP e sempre com criptografia.
class ClassEmail
{
public:
    using Executor = std::function<void(const std::function<void(void)>&)>; // quem espera (ver ClassSefaz)

    struct Conta
    {
        wxString servidor;
        int porta = 587;
        bool starttls = true; // senao, SSL/TLS desde o comeco
        wxString usuario, senha, remetente, nome;
        wxString copia;      // oculta; pode ter mais de um
        std::string confiar; // certificado a mais em que confiar, em PEM, so para os testes
    };
    struct Anexo
    {
        wxString nome; // so com letras sem acento
        std::string conteudo;
    };
    struct Mensagem
    {
        wxString para; // um ou mais, separados por virgula, ponto e virgula ou espaco
        wxString assunto, texto;
        std::vector<Anexo> anexos;
    };

    // Lanca ERPException se a empresa nao tiver a conta configurada.
    static Conta DaEmpresa(ClassDatabase& database, const wxString& empresa);

    // Volta se o servidor aceitou a mensagem. Se nao, lanca ERPException.
    static void Enviar(const Conta& conta, const Mensagem& mensagem, const Executor& executor = nullptr);

    // Os enderecos do texto. Lanca ERPException se um deles nao for um e-mail.
    static std::vector<wxString> Enderecos(const wxString& texto);
};
