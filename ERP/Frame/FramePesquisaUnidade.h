#pragma once

#include "FramePesquisa.h"

// Pesquisa de unidades.
class FramePesquisaUnidade : public FramePesquisa
{
public:
    FramePesquisaUnidade(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "unidade", database) {}
};
