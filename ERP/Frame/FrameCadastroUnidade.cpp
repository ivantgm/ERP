#include "FrameCadastroUnidade.h"
#include "FramePesquisaUnidade.h"

FrameCadastroUnidade::FrameCadastroUnidade(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "unidade", database)
{
    SetSize(FromDIP(wxSize(520, 240)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroUnidade::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaUnidade>(this, Database());
}
