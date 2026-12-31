#pragma once

#include "FrameCadastroTitulo.h"
#include "FramePesquisaContaReceber.h"

// Contas a receber.
class FrameCadastroContaReceber : public FrameCadastroTitulo
{
public:
    FrameCadastroContaReceber(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FrameCadastroTitulo(parent, "conta_receber", "R", database) {}

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override { return std::make_unique<FramePesquisaContaReceber>(this, Database()); }
};
