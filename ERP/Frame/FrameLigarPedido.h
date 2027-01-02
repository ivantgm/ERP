#pragma once

#include "ClassRecebimentoPedido.h"
#include "FrameBasico.h"
#include <wx/grid.h>
#include <memory>

// Liga os itens de uma entrada de compra aos pedidos abertos do fornecedor. Cada linha e um item da entrada com um item de
// pedido do mesmo produto. O que ainda nao foi decidido ja vem com uma proposta, da entrega mais antiga para a mais nova.
//
// So muda o JSON da entrada, e quem grava e a tela dela.
class FrameLigarPedido : public FrameBasico<wxDialog>
{
public:
    using Json = ClassRecebimentoPedido::Json;

    // Lanca ERPException se nao houver o que ligar.
    FrameLigarPedido(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const Json& compra);

    const Json& Itens(void) const { return compra.at("itens"); } // ja ligados, depois do OK

private:
    struct Linha
    {
        size_t item; // da entrada
        ClassRecebimentoPedido::Item pedido;
        Decimal liga;
    };
    ClassRecebimentoPedido recebimento;
    Json compra;
    std::vector<Linha> linhas;
    wxGrid* m_grid;
    wxStaticText* m_lblResumo;

    void Montar(void); // as linhas, pelas ligacoes que estao na entrada
    void Mostrar(void);
    void Resumir(void);
    Decimal Ligada(size_t item) const;
    void OnMudando(wxGridEvent& event);
    void OnTecla(wxKeyEvent& event);
    void OnOk(wxCommandEvent& event);
};
