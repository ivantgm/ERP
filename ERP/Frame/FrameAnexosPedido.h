#pragma once

#include "ClassPedidoCompra.h"
#include "FrameBasico.h"
#include "Grid.h"
#include <memory>

// Arquivos guardados com um pedido de compra, como a proposta do fornecedor. Abrir mostra uma copia, no programa que o
// computador usa para aquele tipo de arquivo.
class FrameAnexosPedido : public FrameBasico<wxDialog>
{
public:
    FrameAnexosPedido(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& id);

private:
    ClassPedidoCompra pedido;
    const wxString id;
    Grid* m_grid;

    void Mostrar(void);
    wxString Escolhido(void) const; // lanca ERPException se nao houver
    void Incluir(void);
    void Abrir(void);
    void Salvar(void);
    void Excluir(void);
};
