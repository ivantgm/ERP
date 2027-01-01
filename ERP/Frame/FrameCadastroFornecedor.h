#pragma once

#include "FrameCadastroPessoa.h"

// Fornecedores: uma pessoa mais os campos da tabela fornecedor (ver "herda" em ClassEstrutura).
class FrameCadastroFornecedor : public FrameCadastroPessoa
{
public:
    FrameCadastroFornecedor(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    // Confere a aba Produtos: cada codigo, na mesma unidade, e de um produto so.
    void AntesDeGravar(Json& registro) override;
};
