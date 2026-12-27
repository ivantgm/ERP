#include "FrameCadastroTransportadora.h"
#include "FramePesquisaTransportadora.h"

FrameCadastroTransportadora::FrameCadastroTransportadora(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastroPessoa(parent, "transportadora", database)
{
}

std::unique_ptr<FramePesquisa> FrameCadastroTransportadora::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaTransportadora>(this, Database());
}
