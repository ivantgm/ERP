#pragma once

#include "FramePesquisa.h"

// Pesquisa das aliquotas do IPI.
class FramePesquisaIPI : public FramePesquisa
{
public:
    FramePesquisaIPI(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "ipi", database)
    {
        SetSize(FromDIP(wxSize(1100, 480)));
        CentreOnParent();
    }
};
