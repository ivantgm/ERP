#include "FrameCadastroMunicipio.h"
#include "FramePesquisaMunicipio.h"

FrameCadastroMunicipio::FrameCadastroMunicipio(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "municipio", database)
{
    SetSize(FromDIP(wxSize(620, 240)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroMunicipio::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaMunicipio>(this, Database());
}
