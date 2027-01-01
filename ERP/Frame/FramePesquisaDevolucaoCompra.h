#pragma once

#include "FramePesquisa.h"

// Pesquisa de devolucoes de compra, com as mais novas primeiro.
class FramePesquisaDevolucaoCompra : public FramePesquisa
{
public:
    FramePesquisaDevolucaoCompra(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "devolucao_compra", database)
    {
        SetSize(FromDIP(wxSize(1000, 520)));
        CentreOnParent();
    }
};
