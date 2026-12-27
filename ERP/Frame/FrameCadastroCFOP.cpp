#include "FrameCadastroCFOP.h"
#include "FramePesquisaCFOP.h"

FrameCadastroCFOP::FrameCadastroCFOP(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "cfop", database)
{
    SetSize(FromDIP(wxSize(720, 440)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroCFOP::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaCFOP>(this, Database());
}
