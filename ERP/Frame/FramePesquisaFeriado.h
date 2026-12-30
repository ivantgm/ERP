#pragma once

#include "FramePesquisa.h"

// Pesquisa de feriados.
class FramePesquisaFeriado : public FramePesquisa
{
public:
    FramePesquisaFeriado(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "feriado", database)
    {
        SetSize(FromDIP(wxSize(560, 480)));
        CentreOnParent();
    }
};
