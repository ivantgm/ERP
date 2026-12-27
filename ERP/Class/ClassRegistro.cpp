#include "ClassRegistro.h"
#include "ClassConfig.h"
#include <nlohmann/json.hpp>

using Json = nlohmann::ordered_json;

ClassRegistro::ClassRegistro(const wxString& caminho)
    : db(ClassConfig::Arquivo()), caminho(caminho)
{
    db.Conectar();
}

wxString ClassRegistro::CaminhoConexao(long long conexao)
{
    return wxString::Format("Conexoes\\%lld", conexao);
}

wxString ClassRegistro::CaminhoUsuario(const ClassDatabase& database)
{
    return CaminhoConexao(database.Conexao()) + wxString::Format("\\Usuarios\\%lld", database.Usuario());
}

std::optional<wxString> ClassRegistro::Ler(const wxString& nome, const wxString& tipo)
{
    const DataSet dados = db.Execute("SELECT valor FROM registro WHERE caminho = " + db.Escapar(caminho)
        + " AND nome = " + db.Escapar(nome) + " AND tipo = " + db.Escapar(tipo));
    return dados.linhas.empty() ? std::nullopt : std::optional<wxString>(dados.linhas[0][0]);
}

void ClassRegistro::Gravar(const wxString& nome, const wxString& tipo, const wxString& valor)
{
    db.Execute("INSERT INTO registro(caminho, nome, tipo, valor) VALUES(" + db.Escapar(caminho) + ", "
        + db.Escapar(nome) + ", " + db.Escapar(tipo) + ", " + db.Escapar(valor) + ") "
        "ON CONFLICT(caminho, nome) DO UPDATE SET tipo = excluded.tipo, valor = excluded.valor");
}

wxString ClassRegistro::LerTexto(const wxString& nome, const wxString& padrao)
{
    return Ler(nome, "texto").value_or(padrao);
}

long long ClassRegistro::LerInteiro(const wxString& nome, long long padrao)
{
    long long valor;
    const auto lido = Ler(nome, "inteiro");
    return lido && lido->ToLongLong(&valor) ? valor : padrao;
}

std::vector<wxString> ClassRegistro::LerLista(const wxString& nome)
{
    std::vector<wxString> valor;
    if (const auto lido = Ler(nome, "lista")) {
        const Json lista = Json::parse(lido->utf8_string(), nullptr, false); // invalida: fica vazia
        for (const auto& item : lista.is_array() ? lista : Json::array()) {
            if (item.is_string()) {
                valor.push_back(wxString::FromUTF8(item.get<std::string>()));
            }
        }
    }
    return valor;
}

void ClassRegistro::GravarTexto(const wxString& nome, const wxString& valor)
{
    Gravar(nome, "texto", valor);
}

void ClassRegistro::GravarInteiro(const wxString& nome, long long valor)
{
    Gravar(nome, "inteiro", wxString::Format("%lld", valor));
}

void ClassRegistro::GravarLista(const wxString& nome, const std::vector<wxString>& valor)
{
    Json lista = Json::array();
    for (const wxString& item : valor) {
        lista.push_back(item.utf8_string());
    }
    Gravar(nome, "lista", wxString::FromUTF8(lista.dump()));
}

void ClassRegistro::Apagar(const wxString& nome)
{
    db.Execute("DELETE FROM registro WHERE caminho = " + db.Escapar(caminho) + " AND nome = " + db.Escapar(nome));
}

void ClassRegistro::ApagarTudo(void)
{
    const wxString dentro = db.Escapar(caminho + "\\");
    db.Execute("DELETE FROM registro WHERE caminho = " + db.Escapar(caminho)
        + " OR substr(caminho, 1, length(" + dentro + ")) = " + dentro + " COLLATE NOCASE");
}
