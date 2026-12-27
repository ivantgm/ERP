#pragma once

#include "FramePesquisa.h"

// Pesquisa da classificacao do Imposto Seletivo.
class FramePesquisaClassTribIS : public FramePesquisa
{
public:
    FramePesquisaClassTribIS(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "cclasstrib_is", database)
    {
        SetSize(FromDIP(wxSize(900, 480)));
        CentreOnParent();
    }
};
