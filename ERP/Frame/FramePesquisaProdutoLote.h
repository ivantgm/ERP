#pragma once

#include "FramePesquisa.h"

// Pesquisa de lotes.
class FramePesquisaProdutoLote : public FramePesquisa
{
public:
    FramePesquisaProdutoLote(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "produto_lote", database)
    {
        SetSize(FromDIP(wxSize(900, 480)));
        CentreOnParent();
    }
};
