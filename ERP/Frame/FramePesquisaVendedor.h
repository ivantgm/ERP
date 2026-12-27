#pragma once

#include "FramePesquisaPessoa.h"

// Pesquisa de vendedores: as colunas de pessoa e as proprias.
class FramePesquisaVendedor : public FramePesquisaPessoa
{
public:
    FramePesquisaVendedor(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisaPessoa(parent, "vendedor", database) {}
};
