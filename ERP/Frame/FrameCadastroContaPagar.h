#pragma once

#include "FrameCadastroTitulo.h"
#include "FramePesquisaContaPagar.h"

// Contas a pagar.
class FrameCadastroContaPagar : public FrameCadastroTitulo
{
public:
    FrameCadastroContaPagar(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FrameCadastroTitulo(parent, "conta_pagar", "P", database) {}

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override { return std::make_unique<FramePesquisaContaPagar>(this, Database()); }
};
