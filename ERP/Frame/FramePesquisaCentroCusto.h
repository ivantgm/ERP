#pragma once

#include "FramePesquisa.h"

// Pesquisa de centros de custo.
class FramePesquisaCentroCusto : public FramePesquisa
{
public:
    FramePesquisaCentroCusto(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "centro_custo", database)
    {
        SetSize(FromDIP(wxSize(560, 440)));
        CentreOnParent();
    }
};
