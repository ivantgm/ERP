#include "FrameCadastroNCM.h"
#include "FramePesquisaNCM.h"

FrameCadastroNCM::FrameCadastroNCM(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "ncm", database)
{
    SetSize(FromDIP(wxSize(720, 380)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroNCM::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaNCM>(this, Database());
}
