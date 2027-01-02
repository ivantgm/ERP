#pragma once

#include "ClassControlePedido.h"
#include "FrameBasico.h"
#include "Grid.h"
#include <memory>

// Tudo o que aconteceu com um pedido de compra depois de digitado, com o PDF de cada envio.
class FrameHistoricoPedido : public FrameBasico<wxDialog>
{
public:
    FrameHistoricoPedido(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& id);

private:
    ClassControlePedido controle;
    Grid* m_grid;

    void AbrirPDF(void);
};
