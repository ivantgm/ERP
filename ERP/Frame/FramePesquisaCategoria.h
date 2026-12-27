#pragma once

#include "FramePesquisa.h"

// Pesquisa de categorias, pelo caminho completo.
class FramePesquisaCategoria : public FramePesquisa
{
public:
    FramePesquisaCategoria(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "categoria", database)
    {
        SetSize(FromDIP(wxSize(640, 480)));
        CentreOnParent();
    }
};
