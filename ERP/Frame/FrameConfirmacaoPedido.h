#pragma once

#include "ClassControlePedido.h"
#include "DateTextCtrl.h"
#include "FrameBasico.h"

// Registra a resposta do fornecedor a um pedido de compra: o dia, o numero do pedido no sistema dele e a nova previsao de
// entrega.
class FrameConfirmacaoPedido : public FrameBasico<wxDialog>
{
public:
    FrameConfirmacaoPedido(wxWindow* parent, ClassDatabase& database, const ClassControlePedido::Json& pedido);

private:
    ClassControlePedido controle;
    const ClassControlePedido::Json pedido;
    DateTextCtrl* m_txtData;
    wxTextCtrl* m_txtNumero;
    DateTextCtrl* m_txtEntrega;

    void Confirmar(void);
};
