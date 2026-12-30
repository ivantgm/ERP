#include "FrameCadastroCentroCusto.h"
#include "FramePesquisaCentroCusto.h"
#include "Util.h"

FrameCadastroCentroCusto::FrameCadastroCentroCusto(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "centro_custo", database)
{
    SetSize(FromDIP(wxSize(520, 240)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroCentroCusto::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaCentroCusto>(this, Database());
}

void FrameCadastroCentroCusto::AntesDeGravar(Json& registro)
{
    registro["nome"] = TextoDoJson(registro.at("nome")).Strip(wxString::both).utf8_string();
}
