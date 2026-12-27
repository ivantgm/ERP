#include "ClassDatabase.h"
#include <algorithm>

// A crase serve para o MySQL e o SQLite. No SQLite, entre aspas duplas, uma
// coluna que nao existe viraria um texto, sem erro.
wxString ClassDatabase::EscaparNome(const wxString& nome) const
{
    wxString valor = nome;
    valor.Replace("`", "``");
    return "`" + valor + "`";
}

long long ClassDatabase::UltimoId(void)
{
    long long id = 0;
    if (!Execute(SqlUltimoId()).linhas.at(0).at(0).ToLongLong(&id) || id == 0) {
        throw DatabaseException(L"O banco não informou o código do registro incluído.");
    }
    return id;
}

Transacao::Transacao(ClassDatabase& database)
    : database(database)
{
    database.Execute(database.SqlIniciarTransacao());
}

Transacao::~Transacao(void)
{
    if (!confirmada) {
        try {
            database.Execute("ROLLBACK");
        }
        catch (const DatabaseException&) {
            // o banco pode ja ter desfeito sozinho; vale o erro original
        }
    }
}

void Transacao::Confirmar(void)
{
    database.Execute("COMMIT");
    confirmada = true;
}

bool ClassDatabase::TemColuna(const wxString& tabela, const wxString& coluna)
{
    for (const TabelaInfo& info : GetEstrutura()) {
        if (info.nome.IsSameAs(tabela, false)) {
            return std::any_of(info.campos.begin(), info.campos.end(),
                [&](const TabelaInfo::Campo& campo) { return campo.nome.IsSameAs(coluna, false); });
        }
    }
    return false;
}

std::vector<TabelaInfo> ClassDatabase::GetEstrutura(void)
{
    std::vector<TabelaInfo> tabelas;
    const DataSet dataset = Execute(SqlEstrutura());
    for (const auto& linha : dataset.linhas) {
        if (tabelas.empty() || tabelas.back().nome != linha[0]) {
            tabelas.push_back({ linha[0], {} });
        }
        tabelas.back().campos.push_back({ linha[1], linha[2] });
    }
    return tabelas;
}
