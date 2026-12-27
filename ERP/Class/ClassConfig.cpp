#include "ClassConfig.h"
#include "ClassAtualizacao.h"
#include "ClassRegistro.h"
#include "Util.h"
#include <wx/filename.h>

wxString ClassConfig::Arquivo(void)
{
    return wxFileName(PastaPrograma(), "config.db").GetFullPath();
}

ClassConfig::ClassConfig(void)
    : db(Arquivo())
{
    const bool primeira_vez = !wxFileName::FileExists(Arquivo());
    db.Conectar();
    ClassAtualizacao(db, AtualizacoesConfig()).Aplicar();
    if (primeira_vez) {
        ConfigBanco local; // erp.db, na pasta do programa
        local.nome = "Este computador";
        Salvar(local);
        SalvarLogin(local.id, { "admin", "admin" });
    }
}

std::vector<ConfigBanco> ClassConfig::Listar(void)
{
    const DataSet dados = db.Execute(
        "SELECT id, nome, padrao, tipo, sqlite_arquivo, mysql_host, mysql_porta,"
        " mysql_usuario, mysql_senha, mysql_banco, mysql_ssl "
        "FROM conexao ORDER BY nome");

    std::vector<ConfigBanco> lista;
    for (const auto& linha : dados.linhas) {
        ConfigBanco banco;
        linha[0].ToLongLong(&banco.id);
        banco.nome = linha[1];
        banco.padrao = linha[2] == "1";
        banco.tipo = linha[3] == "mysql" ? TipoBanco::MySQL : TipoBanco::SQLite;
        banco.sqlite_arquivo = linha[4];
        banco.mysql_host = linha[5];
        linha[6].ToInt(&banco.mysql_porta);
        banco.mysql_usuario = linha[7];
        try {
            banco.mysql_senha = Desproteger(linha[8]);
        }
        catch (const ERPException&) {
            banco.senha_ilegivel = true; // nao impede de usar as outras conexoes
        }
        banco.mysql_banco = linha[9];
        banco.mysql_ssl = linha[10] == "1";
        lista.push_back(banco);
    }
    return lista;
}

void ClassConfig::Salvar(ConfigBanco& banco)
{
    const wxString nome = db.Escapar(banco.nome);
    if (!db.Execute(wxString::Format("SELECT 1 FROM conexao WHERE nome = %s AND id <> %lld", nome, banco.id)).linhas.empty()) {
        throw ConfigException(wxString::Format(L"Já existe uma conexão com o nome \"%s\".", banco.nome));
    }

    const wxString tipo = banco.tipo == TipoBanco::MySQL ? "'mysql'" : "'sqlite'";
    const wxString valores =
        nome + ", " + tipo + ", " +
        db.Escapar(banco.sqlite_arquivo) + ", " +
        db.Escapar(banco.mysql_host) + ", " +
        wxString::Format("%d, ", banco.mysql_porta) +
        db.Escapar(banco.mysql_usuario) + ", " +
        db.Escapar(Proteger(banco.mysql_senha)) + ", " +
        db.Escapar(banco.mysql_banco) + ", " +
        (banco.mysql_ssl ? "1" : "0");
    const wxString campos =
        "nome, tipo, sqlite_arquivo, mysql_host, mysql_porta, mysql_usuario, mysql_senha, mysql_banco, mysql_ssl";

    if (banco.id == 0) {
        const DataSet dados = db.Execute(
            "INSERT INTO conexao(" + campos + ") VALUES(" + valores + ") RETURNING id");
        dados.linhas[0][0].ToLongLong(&banco.id);
    }
    else {
        const DataSet dados = db.Execute("UPDATE conexao SET (" + campos + ") = (" + valores + ") "
            + wxString::Format("WHERE id = %lld", banco.id));
        if (dados.linhas_afetadas == 0) {
            throw ConfigException(L"Esta conexão não existe mais.");
        }
    }
    banco.senha_ilegivel = false;
}

void ClassConfig::Excluir(long long id)
{
    // Antes da conexao: o SQLite pode dar o mesmo id a uma conexao nova.
    EsquecerLogin(id);
    ClassRegistro(ClassRegistro::CaminhoConexao(id)).ApagarTudo();
    db.Execute(wxString::Format("DELETE FROM conexao WHERE id = %lld", id));
}

void ClassConfig::DefinirPadrao(long long id)
{
    db.Execute(wxString::Format("UPDATE conexao SET padrao = (id = %lld)", id));
}

LoginSalvo ClassConfig::LerLogin(long long conexao)
{
    const DataSet dados = db.Execute(wxString::Format(
        "SELECT usuario, senha FROM login_salvo WHERE conexao = %lld", conexao));

    LoginSalvo login;
    if (!dados.linhas.empty()) {
        login.usuario = dados.linhas[0][0];
        try {
            login.senha = Desproteger(dados.linhas[0][1]);
        }
        catch (const ERPException&) {
            // Gravada por outro usuario do computador: digita de novo.
        }
    }
    return login;
}

void ClassConfig::SalvarLogin(long long conexao, const LoginSalvo& login)
{
    db.Execute(wxString::Format("INSERT OR REPLACE INTO login_salvo(conexao, usuario, senha) VALUES(%lld, ", conexao)
        + db.Escapar(login.usuario) + ", " + db.Escapar(Proteger(login.senha)) + ")");
}

void ClassConfig::EsquecerLogin(long long conexao)
{
    db.Execute(wxString::Format("DELETE FROM login_salvo WHERE conexao = %lld", conexao));
}
