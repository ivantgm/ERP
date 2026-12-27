#pragma once

#include "FramePesquisa.h"

// Pesquisa de familias tributarias.
class FramePesquisaFamiliaTributaria : public FramePesquisa
{
public:
    FramePesquisaFamiliaTributaria(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "familia_tributaria", database)
    {
        SetSize(FromDIP(wxSize(820, 480)));
        CentreOnParent();
    }
};
