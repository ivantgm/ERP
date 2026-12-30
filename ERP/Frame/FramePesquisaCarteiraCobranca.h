#pragma once

#include "FramePesquisa.h"

// Pesquisa de carteiras de cobranca.
class FramePesquisaCarteiraCobranca : public FramePesquisa
{
public:
    FramePesquisaCarteiraCobranca(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "carteira_cobranca", database)
    {
        SetSize(FromDIP(wxSize(560, 400)));
        CentreOnParent();
    }
};
