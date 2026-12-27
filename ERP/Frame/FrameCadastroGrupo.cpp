#include "FrameCadastroGrupo.h"
#include "FramePesquisaGrupo.h"

FrameCadastroGrupo::FrameCadastroGrupo(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "grupo", database)
{
    SetSize(FromDIP(wxSize(660, 240)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroGrupo::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaGrupo>(this, Database());
}
