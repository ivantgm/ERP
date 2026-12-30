#include "FrameCadastroBanco.h"
#include "FramePesquisaBanco.h"
#include "Util.h"

FrameCadastroBanco::FrameCadastroBanco(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "banco", database)
{
    SetSize(FromDIP(wxSize(640, 260)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroBanco::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaBanco>(this, Database());
}

void FrameCadastroBanco::AntesDeGravar(Json& registro)
{
    registro["nome"] = TextoDoJson(registro.at("nome")).Strip(wxString::both).utf8_string();
}
