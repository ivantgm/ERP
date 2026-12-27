#pragma once

#include "FramePesquisa.h"

// Pesquisa de municipios.
class FramePesquisaMunicipio : public FramePesquisa
{
public:
    FramePesquisaMunicipio(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "municipio", database) {}
};
