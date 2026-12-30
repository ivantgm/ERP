#pragma once

#include "FramePesquisa.h"

// Pesquisa de contas do plano de contas.
class FramePesquisaPlanoContas : public FramePesquisa
{
public:
    FramePesquisaPlanoContas(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "plano_contas", database)
    {
        SetSize(FromDIP(wxSize(760, 520)));
        CentreOnParent();
    }
};
