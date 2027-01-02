#pragma once

#include "ClassControlePedido.h"
#include "FrameBasico.h"
#include <wx/checklst.h>

// Cancela um pedido de compra, ou os itens dele que nao vao mais chegar. Comeca com todos marcados, que e o pedido inteiro ou
// tudo o que falta dele.
class FrameCancelarPedido : public FrameBasico<wxDialog>
{
public:
    FrameCancelarPedido(wxWindow* parent, ClassDatabase& database, const ClassControlePedido::Json& pedido);

    const wxString& Adiantamento(void) const { return adiantamento; } // depois do OK, o que aconteceu com ele

private:
    ClassControlePedido controle;
    const ClassControlePedido::Json pedido;
    const std::vector<size_t> itens; // da lista, na mesma ordem
    bool recebeu = false; // alguma parte do pedido
    wxString adiantamento;
    wxCheckListBox* m_lstItens;
    wxTextCtrl* m_txtMotivo;
    wxStaticText* m_lblResumo;

    std::vector<size_t> Marcados(void) const;
    void Marcar(bool todos);
    void Resumir(void);
    void Confirmar(void);
};
