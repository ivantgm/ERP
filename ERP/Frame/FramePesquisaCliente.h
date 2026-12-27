#pragma once

#include "FramePesquisaPessoa.h"

// Pesquisa de clientes: as colunas de pessoa e as proprias.
class FramePesquisaCliente : public FramePesquisaPessoa
{
public:
    FramePesquisaCliente(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisaPessoa(parent, "cliente", database) {}
};
