#pragma once

#include "ClassRecebimentoPedido.h"
#include "FrameBasico.h"
#include "Grid.h"
#include <memory>

// As entradas de compra que receberam, ou vao receber, os itens de um pedido de compra.
class FrameEntradasPedido : public FrameBasico<wxDialog>
{
public:
    FrameEntradasPedido(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& pedido);

    wxString Compra(void) const { return compra; } // a que a pessoa quer abrir, depois do OK

private:
    Grid* m_grid;
    wxString compra;

    void Abrir(void);
};
