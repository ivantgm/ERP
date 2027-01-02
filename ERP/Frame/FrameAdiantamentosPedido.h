#pragma once

#include "ClassAdiantamento.h"
#include "FrameBasico.h"
#include "Grid.h"
#include <memory>

// Adiantamentos de um pedido de compra (ver ClassAdiantamento): os lancados, o que foi usado em cada compra e o que o
// fornecedor vai devolver. O pagamento e feito em Pagar contas, como o de qualquer conta.
class FrameAdiantamentosPedido : public FrameBasico<wxDialog>
{
public:
    FrameAdiantamentosPedido(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const ClassAdiantamento::Json& pedido);

private:
    ClassAdiantamento adiantamento;
    const ClassAdiantamento::Json pedido;
    const wxString id;
    wxStaticText* m_lblSaldo;
    Grid* m_grid;

    void Mostrar(void);
    void Lancar(void);
    void Cobrar(void);
    void Excluir(void);
};
