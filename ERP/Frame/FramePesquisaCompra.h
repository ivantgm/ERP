#pragma once

#include "FramePesquisa.h"

// Pesquisa de entradas de compra, com as mais novas primeiro.
class FramePesquisaCompra : public FramePesquisa
{
public:
    FramePesquisaCompra(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "compra", database)
    {
        SetSize(FromDIP(wxSize(1100, 520)));
        CentreOnParent();
    }
};
