#pragma once

#include "ClassConsultaFinanceira.h"
#include "FrameBasico.h"
#include "Grid.h"
#include <memory>

// Pedidos de compra que entram em uma linha do fluxo de caixa previsto (ver ClassConsultaFinanceira::PedidosPrevistos).
class FramePedidosPrevistos : public FrameBasico<wxDialog>
{
public:
    FramePedidosPrevistos(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& titulo, const std::vector<ClassConsultaFinanceira::DoPedido>& pedidos);

private:
    std::shared_ptr<ClassDatabase> database;
    Grid* m_grid;

    void Abrir(void);
};
