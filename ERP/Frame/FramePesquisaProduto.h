#pragma once

#include "FramePesquisa.h"

// Pesquisa de produtos.
class FramePesquisaProduto : public FramePesquisa
{
public:
    FramePesquisaProduto(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "produto", database)
    {
        SetSize(FromDIP(wxSize(1000, 520)));
        CentreOnParent();
    }
};
