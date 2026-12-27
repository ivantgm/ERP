#pragma once

#include "FrameCadastro.h"

// CEPs, com os campos do e-DNE dos Correios. Os dados dele sao vendidos, entao a tabela
// comeca vazia. Os enderecos sao preenchidos por ela (ver "busca" em ClassEstrutura).
class FrameCadastroCEP : public FrameCadastro
{
public:
    FrameCadastroCEP(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
};
