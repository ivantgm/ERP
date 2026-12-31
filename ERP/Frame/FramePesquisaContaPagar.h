#pragma once

#include "FramePesquisaTitulo.h"

// Pesquisa de contas a pagar.
class FramePesquisaContaPagar : public FramePesquisaTitulo
{
public:
    FramePesquisaContaPagar(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisaTitulo(parent, "conta_pagar", "P", database) {}
};
