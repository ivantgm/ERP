#pragma once

#include "FramePesquisa.h"

// Pesquisa das aliquotas de ICMS por estado.
class FramePesquisaAliquotaICMS : public FramePesquisa
{
public:
    FramePesquisaAliquotaICMS(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "aliquota_icms_uf", database)
    {
        SetSize(FromDIP(wxSize(640, 480)));
        CentreOnParent();
    }
};
