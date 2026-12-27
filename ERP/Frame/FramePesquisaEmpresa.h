#pragma once

#include "FramePesquisaPessoa.h"

// Pesquisa de empresas: as colunas de pessoa e as proprias, menos as fiscais.
class FramePesquisaEmpresa : public FramePesquisaPessoa
{
public:
    FramePesquisaEmpresa(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisaPessoa(parent, "empresa", database) {}
};
