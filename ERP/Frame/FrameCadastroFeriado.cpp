#include "FrameCadastroFeriado.h"
#include "FramePesquisaFeriado.h"
#include "Util.h"

FrameCadastroFeriado::FrameCadastroFeriado(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "feriado", database)
{
    SetSize(FromDIP(wxSize(520, 260)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroFeriado::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaFeriado>(this, Database());
}

void FrameCadastroFeriado::AntesDeGravar(Json& registro)
{
    registro["nome"] = TextoDoJson(registro.at("nome")).Strip(wxString::both).utf8_string();
    const wxString data = TextoDoJson(registro.at("data")); // em ISO
    if (data.empty()) {
        return; // quem avisa e o campo requerido
    }
    // Dois no mesmo dia nao mudam nada na previsao, mas quase sempre sao um engano.
    const bool todo_ano = registro.at("todo_ano").is_boolean() && registro.at("todo_ano").get<bool>();
    const wxString dia = "SUBSTR(data, 6, 5) = " + Database()->Escapar(data.Mid(5, 5));
    const wxString id = TextoDoJson(registro.at("id"));
    const DataSet dados = Database()->Execute("SELECT nome FROM feriado WHERE u_delete IS NULL AND (" +
        (todo_ano ? dia : "data = " + Database()->Escapar(data) + " OR (todo_ano = 1 AND " + dia + ")") + ")" +
        (id.empty() ? wxString() : " AND id <> " + Database()->Escapar(id)) + " LIMIT 1");
    if (!dados.linhas.empty()) {
        throw CampoException(wxString::Format(L"Já existe um feriado neste dia: %s.", dados.linhas[0][0]), "/data");
    }
}
