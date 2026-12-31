#pragma once

#include "FramePesquisaTitulo.h"

// Pesquisa de contas a receber.
class FramePesquisaContaReceber : public FramePesquisaTitulo
{
public:
    FramePesquisaContaReceber(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisaTitulo(parent, "conta_receber", "R", database) {}
};
