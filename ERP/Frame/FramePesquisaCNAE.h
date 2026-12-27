#pragma once

#include "FramePesquisa.h"

// Pesquisa de CNAE.
class FramePesquisaCNAE : public FramePesquisa
{
public:
    FramePesquisaCNAE(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "cnae", database)
    {
        SetSize(FromDIP(wxSize(900, 480))); // as descricoes sao longas
        CentreOnParent();
    }
};
