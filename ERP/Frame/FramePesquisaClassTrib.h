#pragma once

#include "FramePesquisa.h"

// Pesquisa da classificacao do IBS e da CBS.
class FramePesquisaClassTrib : public FramePesquisa
{
public:
    FramePesquisaClassTrib(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "cclasstrib", database)
    {
        SetSize(FromDIP(wxSize(900, 480)));
        CentreOnParent();
    }
};
