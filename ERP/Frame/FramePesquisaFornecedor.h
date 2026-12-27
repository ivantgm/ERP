#pragma once

#include "FramePesquisaPessoa.h"

// Pesquisa de fornecedores: as colunas de pessoa e as proprias.
class FramePesquisaFornecedor : public FramePesquisaPessoa
{
public:
    FramePesquisaFornecedor(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisaPessoa(parent, "fornecedor", database) {}
};
