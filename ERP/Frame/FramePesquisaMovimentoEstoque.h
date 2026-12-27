#pragma once

#include "FramePesquisa.h"

// Pesquisa de movimentos de estoque, com os mais novos primeiro.
class FramePesquisaMovimentoEstoque : public FramePesquisa
{
public:
    FramePesquisaMovimentoEstoque(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "produto_estoque", database)
    {
        SetSize(FromDIP(wxSize(1100, 520)));
        CentreOnParent();
    }
};
