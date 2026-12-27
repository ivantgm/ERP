#include "FrameCadastroCEP.h"
#include "FramePesquisaCEP.h"

FrameCadastroCEP::FrameCadastroCEP(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "cep", database)
{
    SetSize(FromDIP(wxSize(720, 340)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroCEP::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaCEP>(this, Database());
}
