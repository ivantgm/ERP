#pragma once

#include "FramePesquisa.h"

// Pesquisa de notas fiscais, com as mais novas primeiro.
class FramePesquisaNotaFiscal : public FramePesquisa
{
public:
    FramePesquisaNotaFiscal(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "nota_fiscal", database)
    {
        SetSize(FromDIP(wxSize(1100, 520)));
        CentreOnParent();
    }
};
