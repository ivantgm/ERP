#pragma once

#include <wx/string.h>

enum class TipoBanco
{
    SQLite,
    MySQL
};

// Dados de uma conexao cadastrada no config.db.
struct ConfigBanco
{
    long long id = 0; // 0 = ainda nao gravada
    wxString nome;
    bool padrao = false; // ja vem escolhida na tela de login
    TipoBanco tipo = TipoBanco::SQLite;

    wxString sqlite_arquivo = "erp.db";

    wxString mysql_host = "localhost";
    int mysql_porta = 3306;
    wxString mysql_usuario;
    wxString mysql_senha;
    wxString mysql_banco;
    bool mysql_ssl = false; // exige conexao criptografada com certificado valido

    // A senha gravada nao pode ser lida (outro usuario do Windows).
    bool senha_ilegivel = false;
};

// Usuario e senha do ERP salvos na tela de login, um por conexao.
struct LoginSalvo
{
    wxString usuario; // vazio = nada salvo
    wxString senha;   // vazia se foi gravada por outro usuario do Windows
};
