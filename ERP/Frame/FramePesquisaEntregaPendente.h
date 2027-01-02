#pragma once

#include "FramePesquisa.h"

class LookupChoice;

// O que falta chegar dos pedidos de compra, uma linha para cada entrega, com as atrasadas em destaque. Usa a FramePesquisa pela
// procura, pelas paginas e pela ordem, mas nao escolhe um registro: o botao Abrir pedido mostra o da linha.
class FramePesquisaEntregaPendente : public FramePesquisa
{
public:
    FramePesquisaEntregaPendente(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    DataSet Buscar(const wxString& texto, int pular, int quantidade, const std::vector<OrdemCampo>& ordem) override;
    std::vector<DataSet::Coluna> Colunas(void) const override;
    bool TemRegistros(void) override;
    wxString ProcurarExcluido(const wxString& texto) override;
    void AoMostrar(void) override;
    void Escolher(void) override;

private:
    wxChoice* m_choMostrar;
    LookupChoice* m_choFornecedor;
    LookupChoice* m_choProduto;
    std::vector<bool> atrasadas; // da pagina
};
