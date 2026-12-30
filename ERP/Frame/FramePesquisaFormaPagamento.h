#pragma once

#include "FramePesquisa.h"

// Pesquisa de formas de pagamento.
class FramePesquisaFormaPagamento : public FramePesquisa
{
public:
    FramePesquisaFormaPagamento(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "forma_pagamento", database)
    {
        SetSize(FromDIP(wxSize(860, 440)));
        CentreOnParent();
    }
};
