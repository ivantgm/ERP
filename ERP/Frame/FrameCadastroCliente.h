#pragma once

#include "FrameCadastroPessoa.h"

// Clientes: uma pessoa mais os campos da tabela cliente (ver "herda" em ClassEstrutura) e os
// dependentes, que sao outras pessoas.
class FrameCadastroCliente : public FrameCadastroPessoa
{
public:
    FrameCadastroCliente(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    void AntesDeGravar(Json& registro) override;
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
};
