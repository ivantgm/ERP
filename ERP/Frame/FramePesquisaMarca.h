#pragma once

#include "FramePesquisa.h"

// Pesquisa de marcas.
class FramePesquisaMarca : public FramePesquisa
{
public:
    FramePesquisaMarca(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "marca", database) {}
};
