#include "ClassAtualizacao.h"
#include <wx/datetime.h>
#include <set>

// Trava do MySQL para dois computadores nao atualizarem o mesmo banco juntos.
static const char* NOME_TRAVA = "MD5(CONCAT('erp_atualizacao_', DATABASE()))";

bool ClassAtualizacao::ExisteControle(void)
{
    for (const auto& tabela : database.GetEstrutura()) {
        if (tabela.nome.Lower() == "atualizacao") {
            return true;
        }
    }
    return false;
}

bool ClassAtualizacao::BancoDeOutroPrograma(void)
{
    return !ExisteControle() && !database.GetEstrutura().empty();
}

std::vector<Atualizacao> ClassAtualizacao::Pendentes(void)
{
    std::set<int> aplicadas;
    if (ExisteControle()) {
        for (const auto& linha : database.Execute("SELECT numero, descricao FROM atualizacao").linhas) {
            int numero = 0;
            linha[0].ToInt(&numero);
            // As atualizacoes de antes do ultimo "resetar tudo" viraram uma so (ver Atualizacoes.cpp).
            if (numero == lista.front().numero && linha[1] != lista.front().descricao) {
                throw DatabaseException(L"Este banco foi criado por uma versão de teste do ERP e não serve para esta. "
                    L"Apague ou renomeie o arquivo do banco, ou use outro banco, para o ERP criar um novo.\n\n" +
                    database.Descricao());
            }
            aplicadas.insert(numero);
        }
    }

    const int ultima = lista.back().numero;
    if (!aplicadas.empty() && *aplicadas.rbegin() > ultima) {
        throw DatabaseException(wxString::Format(
            L"Este banco está na versão %d, mais nova que a deste programa (%d). Atualize o ERP para continuar.",
            *aplicadas.rbegin(), ultima));
    }

    std::vector<Atualizacao> pendentes;
    for (const auto& atualizacao : lista) {
        if (aplicadas.count(atualizacao.numero) == 0) {
            pendentes.push_back(atualizacao);
        }
    }
    return pendentes;
}

void ClassAtualizacao::Aplicar(void)
{
    if (database.Tipo() != TipoBanco::MySQL) {
        AplicarPendentes();
        return;
    }

    const DataSet trava = database.Execute(wxString::Format("SELECT GET_LOCK(%s, 10)", NOME_TRAVA));
    if (trava.linhas.empty() || trava.linhas[0][0] != "1") {
        throw DatabaseException(L"Outro computador está atualizando este banco. Tente novamente em instantes.");
    }
    const wxString liberar = wxString::Format("SELECT RELEASE_LOCK(%s)", NOME_TRAVA);
    try {
        AplicarPendentes();
    }
    catch (...) {
        try {
            database.Execute(liberar);
        }
        catch (const DatabaseException&) {
            // a trava cai junto com a conexao; vale o erro original
        }
        throw;
    }
    database.Execute(liberar);
}

void ClassAtualizacao::AplicarPendentes(void)
{
    if (!ExisteControle()) {
        database.Execute(
            "CREATE TABLE IF NOT EXISTS atualizacao("
            "    numero INT NOT NULL PRIMARY KEY,"
            "    descricao VARCHAR(200) NOT NULL,"
            "    aplicada_em VARCHAR(19) NOT NULL"
            ")");
    }
    for (const auto& atualizacao : Pendentes()) {
        try {
            AplicarUma(atualizacao);
        }
        catch (const DatabaseException& e) {
            throw DatabaseException(wxString::Format(
                L"Falha na atualização %d do banco (%s).\n\n%s",
                atualizacao.numero, atualizacao.descricao, e.Mensagem()));
        }
    }
}

void ClassAtualizacao::Desfazer(void)
{
    try {
        database.Execute("ROLLBACK");
    }
    catch (const DatabaseException&) {
        // o banco pode ja ter desfeito sozinho; vale o erro original
    }
}

void ClassAtualizacao::IncluirDados(const Atualizacao& atualizacao)
{
    if (atualizacao.dados) {
        for (const wxString& comando : atualizacao.dados()) {
            database.Execute(comando);
        }
    }
}

void ClassAtualizacao::AplicarUma(const Atualizacao& atualizacao)
{
    const wxString registrar = wxString::Format(
        "INSERT INTO atualizacao(numero, descricao, aplicada_em) VALUES(%d, %s, %s)",
        atualizacao.numero, database.Escapar(atualizacao.descricao),
        database.Escapar(wxDateTime::Now().FormatISOCombined(' ')));

    if (database.Tipo() == TipoBanco::MySQL) {
        try {
            for (const auto& comando : atualizacao.mysql) {
                database.Execute(comando);
            }
            IncluirDados(atualizacao);
            database.Execute(registrar);
            database.Execute("COMMIT"); // se a atualizacao abriu uma transacao
        }
        catch (...) {
            Desfazer();
            throw;
        }
        return;
    }

    database.Execute("BEGIN IMMEDIATE");
    try {
        // Com o banco travado, confere se outro ERP nao aplicou antes.
        const wxString consulta = wxString::Format("SELECT 1 FROM atualizacao WHERE numero = %d", atualizacao.numero);
        if (database.Execute(consulta).linhas.empty()) {
            database.Execute(atualizacao.sqlite);
            IncluirDados(atualizacao);
            database.Execute(registrar);
        }
        database.Execute("COMMIT");
    }
    catch (...) {
        Desfazer();
        throw;
    }
}
