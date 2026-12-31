#pragma once

#include "FramePesquisa.h"

// Pesquisa das regras do extrato.
class FramePesquisaExtratoClassificacao : public FramePesquisa
{
public:
    FramePesquisaExtratoClassificacao(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "extrato_classificacao", database)
    {
        SetSize(FromDIP(wxSize(860, 440)));
        CentreOnParent();
    }
};
