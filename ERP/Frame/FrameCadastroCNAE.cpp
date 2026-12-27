#include "FrameCadastroCNAE.h"
#include "FramePesquisaCNAE.h"

FrameCadastroCNAE::FrameCadastroCNAE(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "cnae", database)
{
    SetSize(FromDIP(wxSize(720, 320)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroCNAE::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaCNAE>(this, Database());
}
