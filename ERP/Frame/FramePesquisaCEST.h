#pragma once

#include "FramePesquisa.h"

// Pesquisa de CEST.
class FramePesquisaCEST : public FramePesquisa
{
public:
    FramePesquisaCEST(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "cest", database)
    {
        SetSize(FromDIP(wxSize(900, 480)));
        CentreOnParent();
    }
};
