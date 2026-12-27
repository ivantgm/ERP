#pragma once

#include "FramePesquisa.h"

// Pesquisa das aliquotas do IBS e da CBS.
class FramePesquisaAliquotaIBSCBS : public FramePesquisa
{
public:
    FramePesquisaAliquotaIBSCBS(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, "aliquota_ibs_cbs", database)
    {
        SetSize(FromDIP(wxSize(720, 480)));
        CentreOnParent();
    }
};
