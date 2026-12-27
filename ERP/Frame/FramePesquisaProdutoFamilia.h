#pragma once

#include "FramePesquisa.h"

// Pesquisa de familias de produtos.
class FramePesquisaProdutoFamilia : public FramePesquisa
{
public:
    FramePesquisaProdutoFamilia(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "produto_familia", database)
    {
        SetSize(FromDIP(wxSize(720, 480)));
        CentreOnParent();
    }
};
