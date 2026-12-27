#pragma once

#include "FramePesquisaPessoa.h"

// Pesquisa de transportadoras: as colunas de pessoa e as proprias.
class FramePesquisaTransportadora : public FramePesquisaPessoa
{
public:
    FramePesquisaTransportadora(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisaPessoa(parent, "transportadora", database) {}
};
