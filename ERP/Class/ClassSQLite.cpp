#include "ClassSQLite.h"
#include "Util.h"
#include <sqlite3.h>
#include <wx/datetime.h>
#include <wx/filename.h>
#include <memory>

namespace {
    // Libera o comando tambem quando uma excecao interrompe a execucao.
    struct FinalizarStmt { void operator()(sqlite3_stmt* stmt) const { sqlite3_finalize(stmt); } };
    using StmtPtr = std::unique_ptr<sqlite3_stmt, FinalizarStmt>;
}

// Funcoes SQL que trocam um texto por converter(texto).
template <wxString (*converter)(const wxString&)>
static void Converter(sqlite3_context* contexto, int, sqlite3_value** valores)
{
    const char* valor = reinterpret_cast<const char*>(sqlite3_value_text(valores[0]));
    if (!valor) {
        sqlite3_result_null(contexto);
        return;
    }
    const std::string texto = converter(TextoDoBanco(valor, sqlite3_value_bytes(valores[0]))).utf8_string();
    sqlite3_result_text(contexto, texto.data(), static_cast<int>(texto.size()), SQLITE_TRANSIENT);
}

// O lower() do SQLite so troca as letras sem acento.
static wxString Minusculas(const wxString& texto)
{
    return texto.Lower();
}

ClassSQLite::ClassSQLite(const wxString& arquivo)
    : arquivo(arquivo)
{
}

ClassSQLite::~ClassSQLite(void)
{
    ClassSQLite::Desconectar();
}

void ClassSQLite::Conectar(void)
{
    Desconectar();

    if (sqlite3_open(arquivo.utf8_str(), &db) != SQLITE_OK) {
        const wxString mensagem = wxString::Format(L"Erro ao abrir o banco SQLite \"%s\": %s",
            arquivo, wxString::FromUTF8(sqlite3_errmsg(db)));
        Desconectar();
        throw DatabaseException(mensagem);
    }
    sqlite3_busy_timeout(db, 5000);
    sqlite3_create_function(db, "erp_minusculas", 1, SQLITE_UTF8 | SQLITE_DETERMINISTIC, nullptr, Converter<Minusculas>, nullptr, nullptr);
    sqlite3_create_function(db, "erp_sem_acentos", 1, SQLITE_UTF8 | SQLITE_DETERMINISTIC, nullptr, Converter<SemAcentos>, nullptr, nullptr);

    // sqlite3_open nao le o arquivo; a consulta confirma que ele e um banco valido.
    try {
        Execute("PRAGMA foreign_keys = ON; SELECT count(*) FROM sqlite_master;");
    }
    catch (...) {
        Desconectar();
        throw;
    }
}

void ClassSQLite::Desconectar(void)
{
    if (db) {
        sqlite3_close(db);
        db = nullptr;
    }
}

DataSet ClassSQLite::Execute(const wxString& sql)
{
    if (!db) {
        throw DatabaseException(L"Não há conexão com o banco de dados.");
    }

    DataSet dataset;
    const auto buffer = sql.utf8_str();
    const char* resto = buffer.data();
    while (*resto) {
        sqlite3_stmt* preparado = nullptr;
        if (sqlite3_prepare_v2(db, resto, -1, &preparado, &resto) != SQLITE_OK) {
            throw DatabaseException(wxString::Format(L"Erro ao preparar o comando: %s",
                wxString::FromUTF8(sqlite3_errmsg(db))));
        }
        const StmtPtr guarda(preparado);
        sqlite3_stmt* stmt = guarda.get();
        if (!stmt) {
            continue; // apenas espacos ou comentario
        }

        dataset = DataSet();
        const int total_colunas = sqlite3_column_count(stmt);
        for (int i = 0; i < total_colunas; i++) {
            dataset.colunas.push_back({ wxString::FromUTF8(sqlite3_column_name(stmt, i)), false });
        }
        std::vector<bool> tem_numero(total_colunas, false), tem_texto(total_colunas, false);

        const int alteracoes_antes = sqlite3_total_changes(db);
        int retorno;
        while ((retorno = sqlite3_step(stmt)) == SQLITE_ROW) {
            std::vector<wxString> linha;
            linha.reserve(total_colunas);
            for (int i = 0; i < total_colunas; i++) {
                const int tipo = sqlite3_column_type(stmt, i);
                if (tipo == SQLITE_NULL) {
                    linha.push_back(wxEmptyString);
                }
                else if (tipo == SQLITE_BLOB) {
                    tem_texto[i] = true;
                    linha.push_back(wxString::Format("(BLOB %d bytes)", sqlite3_column_bytes(stmt, i)));
                }
                else {
                    (tipo == SQLITE_TEXT ? tem_texto : tem_numero)[i] = true;
                    const char* valor = reinterpret_cast<const char*>(sqlite3_column_text(stmt, i));
                    linha.push_back(TextoDoBanco(valor, sqlite3_column_bytes(stmt, i)));
                }
            }
            dataset.linhas.push_back(std::move(linha));
        }
        if (retorno != SQLITE_DONE) {
            throw DatabaseException(wxString::Format(L"Erro ao executar o comando: %s",
                wxString::FromUTF8(sqlite3_errmsg(db))));
        }
        for (int i = 0; i < total_colunas; i++) {
            dataset.colunas[i].numerica = tem_numero[i] && !tem_texto[i];
        }
        // sqlite3_changes mantem o valor do comando anterior em create, drop, etc.
        if (sqlite3_total_changes(db) != alteracoes_antes) {
            dataset.linhas_afetadas = sqlite3_changes(db);
        }
    }
    return dataset;
}

wxString ClassSQLite::Escapar(const wxString& texto) const
{
    wxString valor = texto;
    valor.Replace("'", "''");
    return "'" + valor + "'";
}

wxString ClassSQLite::FazerCopia(void)
{
    wxFileName copia(arquivo);
    copia.SetName(copia.GetName() + wxDateTime::UNow().Format("-copia-%Y%m%d-%H%M%S-%l"));
    Execute("VACUUM INTO " + Escapar(copia.GetFullPath()));
    return copia.GetFullPath();
}

wxString ClassSQLite::Descricao(void) const
{
    return "SQLite: " + arquivo;
}

wxString ClassSQLite::SqlEstrutura(void) const
{
    return
        "SELECT m.name, p.name, p.type "
        "FROM sqlite_master m "
        "JOIN pragma_table_info(m.name) p "
        "WHERE m.type = 'table' AND m.name NOT LIKE 'sqlite\\_%' ESCAPE '\\' "
        "ORDER BY m.name, p.cid";
}
