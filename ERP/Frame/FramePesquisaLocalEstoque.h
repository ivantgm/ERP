#pragma once

#include "FramePesquisa.h"

// Pesquisa de locais de estoque.
class FramePesquisaLocalEstoque : public FramePesquisa
{
public:
    FramePesquisaLocalEstoque(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "local_estoque", database)
    {
        SetSize(FromDIP(wxSize(760, 440)));
        CentreOnParent();
    }
};
