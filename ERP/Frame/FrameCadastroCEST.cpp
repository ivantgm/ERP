#include "FrameCadastroCEST.h"
#include "FramePesquisaCEST.h"
#include "Vigencia.h"

FrameCadastroCEST::FrameCadastroCEST(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "cest", database)
{
    SetSize(FromDIP(wxSize(720, 380)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroCEST::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaCEST>(this, Database());
}

void FrameCadastroCEST::AntesDeGravar(Json& registro)
{
    registro["ncm"] = AcertarNCMs(registro.at("ncm"), "/ncm");
}
