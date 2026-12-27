#pragma once

#include "FramePesquisa.h"

// Pesquisa de NCM.
class FramePesquisaNCM : public FramePesquisa
{
public:
    FramePesquisaNCM(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "ncm", database)
    {
        SetSize(FromDIP(wxSize(900, 480)));
        CentreOnParent();
    }
};
