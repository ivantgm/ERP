#pragma once

#include "FramePesquisa.h"

// Pesquisa de estados (UF).
class FramePesquisaUF : public FramePesquisa
{
public:
    FramePesquisaUF(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "uf", database) {}
};
