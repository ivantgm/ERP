#pragma once

#include "ClassEfetivacaoCompra.h"
#include "FrameBasico.h"
#include "Grid.h"
#include <vector>

// O que vai acontecer ao efetivar uma compra, para a pessoa conferir antes: o que entra no estoque e no contas a pagar,
// os precos dos produtos, antes e depois, e o que chama a atencao. Se os pedidos tem adiantamento pago, ela pode mudar quanto
// dele vai em cada parcela. Devolve wxID_OK se ela confirmar.
class FrameEfetivarCompra : public FrameBasico<wxDialog>
{
public:
    FrameEfetivarCompra(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const ClassEfetivacaoCompra::Previa& previa);

    const std::vector<Decimal>& Usos(void) const { return usos; } // depois do OK, para a previa

private:
    const std::vector<ClassParcelas::Parcela> parcelas;
    const Decimal disponivel; // dos adiantamentos
    std::vector<Decimal> usos;
    wxGrid* m_gridUsos = nullptr;
    wxStaticText* m_lblUsos = nullptr;

    void CriarUsos(wxSizer* principal);
    void MostrarUso(int linha);
    void OnMudandoUso(wxGridEvent& event);
};
