#pragma once

#include "FramePesquisa.h"

// Pesquisa de contas correntes.
class FramePesquisaContaCorrente : public FramePesquisa
{
public:
    FramePesquisaContaCorrente(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "conta_corrente", database)
    {
        SetSize(FromDIP(wxSize(900, 440)));
        CentreOnParent();
    }
};
