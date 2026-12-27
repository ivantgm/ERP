#pragma once

#include "FrameCadastro.h"

// Unidades de venda e de estoque, como UN, CX e KG, que vao na nota.
class FrameCadastroUnidade : public FrameCadastro
{
public:
    FrameCadastroUnidade(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
};
