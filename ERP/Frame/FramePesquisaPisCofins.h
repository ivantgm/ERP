#pragma once

#include "FramePesquisa.h"

// Pesquisa do PIS e da Cofins diferenciados.
class FramePesquisaPisCofins : public FramePesquisa
{
public:
    FramePesquisaPisCofins(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "pis_cofins", database)
    {
        SetSize(FromDIP(wxSize(900, 480)));
        CentreOnParent();
    }
};
