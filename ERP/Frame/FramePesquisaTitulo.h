#pragma once

#include "FramePesquisa.h"
#include "DateTextCtrl.h"

// Base das pesquisas de contas a pagar e a receber. Alem do texto, filtra pela situacao, que vem da
// data_pagto, e pelo periodo do vencimento, do pagamento
// ou do lancamento, que e o dia em que a conta foi incluida. Abre nas que estao em aberto.
class FramePesquisaTitulo : public FramePesquisa
{
protected:
    FramePesquisaTitulo(wxWindow* parent, const wxString& layout, const char* tipo, std::shared_ptr<ClassDatabase> database);

    DataSet Buscar(const wxString& texto, int pular, int quantidade, const std::vector<OrdemCampo>& ordem) override;
    wxString ProcurarExcluido(const wxString& texto) override;

private:
    enum Situacao { EmAberto, Vencidas, Pagas, Todas }; // na ordem da lista
    enum Periodo { Vencimento, Pagamento, Lancamento };     // idem
    const wxString tipo;
    bool buscou = false;
    wxChoice* m_choSituacao;
    wxChoice* m_choPeriodo;
    DateTextCtrl* m_txtDe;
    DateTextCtrl* m_txtAte;

    bool PorPagamento(void) const { return m_choPeriodo->GetSelection() == Pagamento; }
    void AplicarFiltros(void); // lanca ERPException se uma data for invalida
    void OnTecla(wxKeyEvent& event);
};
