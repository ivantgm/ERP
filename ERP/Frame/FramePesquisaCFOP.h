#pragma once

#include "FramePesquisa.h"

// Pesquisa de CFOP.
class FramePesquisaCFOP : public FramePesquisa
{
public:
    FramePesquisaCFOP(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "cfop", database)
    {
        SetSize(FromDIP(wxSize(900, 480))); // as descricoes sao longas
        CentreOnParent();
    }
};
