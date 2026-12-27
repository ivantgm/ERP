#pragma once

#include "FramePesquisa.h"

// Pesquisa de naturezas de operacao.
class FramePesquisaNaturezaOperacao : public FramePesquisa
{
public:
    FramePesquisaNaturezaOperacao(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "natureza_operacao", database)
    {
        SetSize(FromDIP(wxSize(720, 480)));
        CentreOnParent();
    }
};
