#pragma once

#include "FramePesquisa.h"

// Pesquisa de bancos.
class FramePesquisaBanco : public FramePesquisa
{
public:
    FramePesquisaBanco(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "banco", database)
    {
        SetSize(FromDIP(wxSize(760, 480)));
        CentreOnParent();
    }
};
