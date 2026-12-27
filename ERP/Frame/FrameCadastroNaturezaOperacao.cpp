#include "FrameCadastroNaturezaOperacao.h"
#include "FramePesquisaNaturezaOperacao.h"

FrameCadastroNaturezaOperacao::FrameCadastroNaturezaOperacao(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "natureza_operacao", database)
{
    SetSize(FromDIP(wxSize(680, 280)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroNaturezaOperacao::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaNaturezaOperacao>(this, Database());
}
