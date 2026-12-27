#include "FrameCadastroFornecedor.h"
#include "FramePesquisaFornecedor.h"

FrameCadastroFornecedor::FrameCadastroFornecedor(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastroPessoa(parent, "fornecedor", database)
{
}

std::unique_ptr<FramePesquisa> FrameCadastroFornecedor::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaFornecedor>(this, Database());
}
