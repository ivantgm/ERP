#pragma once

#include "FrameCadastroPessoa.h"

// Vendedores: uma pessoa mais os campos da tabela vendedor (ver "herda" em ClassEstrutura).
class FrameCadastroVendedor : public FrameCadastroPessoa
{
public:
    FrameCadastroVendedor(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    void AntesDeGravar(Json& registro) override;
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
};
