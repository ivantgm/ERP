#pragma once

#include "FramePesquisa.h"

// Pesquisa de condicoes de pagamento.
class FramePesquisaCondicaoPagamento : public FramePesquisa
{
public:
    FramePesquisaCondicaoPagamento(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "condicao_pagamento", database)
    {
        SetSize(FromDIP(wxSize(860, 440)));
        CentreOnParent();
    }
};
