#include "FrameCadastroMarca.h"
#include "FramePesquisaMarca.h"
#include "Util.h"

FrameCadastroMarca::FrameCadastroMarca(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "marca", database)
{
    SetSize(FromDIP(wxSize(520, 240)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroMarca::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaMarca>(this, Database());
}

void FrameCadastroMarca::AntesDeGravar(Json& registro)
{
    registro["nome"] = TextoDoJson(registro.at("nome")).Strip(wxString::both).utf8_string();
}
