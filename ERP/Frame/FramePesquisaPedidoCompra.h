#pragma once

#include "FramePesquisa.h"

class LookupChoice;

// Pesquisa de pedidos de compra, com os mais novos primeiro. Alem do texto, filtra pela situacao, pelo fornecedor, por um
// produto dos itens e pelo periodo do pedido ou da entrega de algum item.
class FramePesquisaPedidoCompra : public FramePesquisa
{
public:
    FramePesquisaPedidoCompra(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    DataSet Buscar(const wxString& texto, int pular, int quantidade, const std::vector<OrdemCampo>& ordem) override;
    wxString ProcurarExcluido(const wxString& texto) override;

private:
    wxChoice* m_choSituacao;
    wxChoice* m_choPeriodo;
    LookupChoice* m_choFornecedor;
    LookupChoice* m_choProduto;

    std::vector<ClassCadastro::Filtrado> Filtros(void) const; // lanca ERPException se uma data for invalida
};
