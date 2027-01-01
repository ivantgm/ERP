#pragma once

#include "FrameBasico.h"
#include "Grid.h"
#include <memory>

// As mudancas do custo, do markup e do preco de venda de um produto, da mais nova para a mais antiga.
class FramePrecoHistorico : public FrameBasico<wxDialog>
{
public:
    FramePrecoHistorico(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& produto, const wxString& sku);
};
