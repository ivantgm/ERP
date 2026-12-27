// A libmariadb usa winsock2, que precisa vir antes de windows.h (wx).
#ifdef _WIN32
#if __has_include(<mysql/mysql.h>)
#define ERP_COM_MYSQL
#include <winsock2.h>
#include <mysql/mysql.h>
#endif
#elif defined(ERP_COM_MYSQL) // definido pelo CMakeLists.txt, se achar a libmariadb
#include <mysql.h>
#endif

#include "ClassMySQL.h"
#include "Util.h"
#include <memory>

ClassMySQL::ClassMySQL(const ConfigBanco& config)
    : config(config)
{
}

ClassMySQL::~ClassMySQL(void)
{
    ClassMySQL::Desconectar();
}

wxString ClassMySQL::Descricao(void) const
{
    return wxString::Format("MySQL: %s@%s:%d/%s",
        config.mysql_usuario, config.mysql_host, config.mysql_porta, config.mysql_banco);
}

wxString ClassMySQL::SqlEstrutura(void) const
{
    return
        "SELECT c.table_name, c.column_name, c.column_type "
        "FROM information_schema.columns c "
        "JOIN information_schema.tables t "
        "ON t.table_schema = c.table_schema AND t.table_name = c.table_name "
        "WHERE c.table_schema = DATABASE() AND t.table_type = 'BASE TABLE' "
        "ORDER BY c.table_name, c.ordinal_position";
}

#ifdef ERP_COM_MYSQL

namespace {
    // Libera o resultado tambem quando uma excecao interrompe a leitura.
    struct LiberarResultado { void operator()(MYSQL_RES* resultado) const { mysql_free_result(resultado); } };
    using ResultadoPtr = std::unique_ptr<MYSQL_RES, LiberarResultado>;
}

void ClassMySQL::Conectar(void)
{
    Desconectar();

    mysql = mysql_init(nullptr);
    if (!mysql) {
        throw DatabaseException(L"Não foi possível iniciar a biblioteca do MySQL.");
    }

    const unsigned int timeout = 5;
    const my_bool ssl = config.mysql_ssl ? 1 : 0;
#ifdef _WIN32
    const auto plugins = (PastaPrograma() + "\\plugins").utf8_str();
#endif
    mysql_options(mysql, MYSQL_OPT_CONNECT_TIMEOUT, &timeout);
    mysql_options(mysql, MYSQL_SET_CHARSET_NAME, "utf8mb4");
#ifdef _WIN32
    mysql_options(mysql, MYSQL_PLUGIN_DIR, plugins.data()); // no Linux, vale a pasta do sistema
#endif
    mysql_options(mysql, MYSQL_OPT_SSL_ENFORCE, &ssl);
    mysql_options(mysql, MYSQL_OPT_SSL_VERIFY_SERVER_CERT, &ssl);

    if (!mysql_real_connect(mysql,
        config.mysql_host.utf8_str(),
        config.mysql_usuario.utf8_str(),
        config.mysql_senha.utf8_str(),
        config.mysql_banco.utf8_str(),
        config.mysql_porta, nullptr, CLIENT_MULTI_STATEMENTS)) {
        const wxString mensagem = wxString::Format(L"Erro ao conectar no MySQL: %s", wxString::FromUTF8(mysql_error(mysql)));
        Desconectar();
        throw DatabaseException(mensagem);
    }
}

void ClassMySQL::Desconectar(void)
{
    if (mysql) {
        mysql_close(mysql);
        mysql = nullptr;
    }
}

DataSet ClassMySQL::Execute(const wxString& sql)
{
    if (!mysql) {
        throw DatabaseException(L"Não há conexão com o banco de dados.");
    }

    // O servidor derruba conexoes paradas. A reconexao perde uma transacao
    // aberta, por isso o comando nao e repetido sem o usuario saber.
    if (mysql_ping(mysql) != 0) {
        Conectar();
        throw DatabaseException(L"A conexão com o MySQL caiu e foi refeita. Execute o comando novamente.");
    }

    DataSet dataset;
    const auto buffer = sql.utf8_str();
    int retorno = mysql_real_query(mysql, buffer.data(), static_cast<unsigned long>(buffer.length()));
    while (retorno == 0) {
        dataset = DataSet();
        const ResultadoPtr guarda(mysql_store_result(mysql));
        MYSQL_RES* resultado = guarda.get();
        if (resultado) {
            const unsigned int total_colunas = mysql_num_fields(resultado);
            const MYSQL_FIELD* campos = mysql_fetch_fields(resultado);
            for (unsigned int i = 0; i < total_colunas; i++) {
                dataset.colunas.push_back({ wxString::FromUTF8(campos[i].name), IS_NUM(campos[i].type) != 0 });
            }
            while (MYSQL_ROW registro = mysql_fetch_row(resultado)) {
                const unsigned long* tamanhos = mysql_fetch_lengths(resultado);
                std::vector<wxString> linha;
                linha.reserve(total_colunas);
                for (unsigned int i = 0; i < total_colunas; i++) {
                    linha.push_back(registro[i] ? TextoDoBanco(registro[i], tamanhos[i]) : wxString());
                }
                dataset.linhas.push_back(std::move(linha));
            }
        }
        else if (mysql_field_count(mysql) == 0) {
            dataset.linhas_afetadas = static_cast<long long>(mysql_affected_rows(mysql));
        }
        else {
            break; // havia resultado, mas a leitura falhou
        }
        retorno = mysql_next_result(mysql); // 0 = ha mais, -1 = fim, >0 = erro
    }

    if (mysql_errno(mysql) != 0) {
        throw DatabaseException(wxString::Format(L"Erro ao executar o comando: %s",
            wxString::FromUTF8(mysql_error(mysql))));
    }
    return dataset;
}

wxString ClassMySQL::Escapar(const wxString& texto) const
{
    const auto origem = texto.utf8_str();
    std::vector<char> destino(origem.length() * 2 + 1);
    if (mysql) {
        mysql_real_escape_string(mysql, destino.data(), origem.data(), static_cast<unsigned long>(origem.length()));
    }
    return "'" + wxString::FromUTF8(destino.data()) + "'";
}

#else

void ClassMySQL::Conectar(void)
{
    throw DatabaseException(L"Este programa foi compilado sem o cliente MySQL.\n\n"
#ifdef _WIN32
        L"Instale a biblioteca com \"vcpkg install libmariadb:x64-windows\" e recompile a solução.");
#else
        L"Instale a biblioteca com \"sudo apt install libmariadb-dev\", configure o CMake de novo e recompile.");
#endif
}

void ClassMySQL::Desconectar(void)
{
}

DataSet ClassMySQL::Execute(const wxString&)
{
    throw DatabaseException(L"Não há conexão com o banco de dados.");
}

wxString ClassMySQL::Escapar(const wxString& texto) const
{
    wxString valor = texto;
    valor.Replace("\\", "\\\\");
    valor.Replace("'", "''");
    return "'" + valor + "'";
}

#endif
