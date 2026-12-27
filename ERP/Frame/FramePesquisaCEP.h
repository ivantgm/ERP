#pragma once

#include "FramePesquisa.h"

// Pesquisa de CEP, tambem pela rua, pelo bairro ou pelo municipio.
class FramePesquisaCEP : public FramePesquisa
{
public:
    FramePesquisaCEP(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "cep", database)
    {
        SetSize(FromDIP(wxSize(900, 480)));
        CentreOnParent();
    }
};
