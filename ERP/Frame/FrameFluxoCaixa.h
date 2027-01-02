#pragma once

#include "FrameConsulta.h"

// Fluxo de caixa previsto: o saldo das contas correntes hoje e o que ha para receber e pagar, por dia, semana ou mes, com o
// que falta receber dos pedidos de compra em uma coluna separada.
class FrameFluxoCaixa : public FrameConsulta
{
public:
    FrameFluxoCaixa(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    DataSet Consultar(void) override;
    Lista Lancamentos(int linha) const override;
    void Ver(int linha) override;

private:
    ClassConsultaFinanceira::Fluxo fluxo; // o da tabela
    std::vector<ClassConsultaFinanceira::DoPedido> pedidos; // idem
    wxString empresa; // idem
    EmpresaChoice* m_choEmpresa;
    DateTextCtrl* m_txtAte;
    wxChoice* m_choAgrupar;
    wxCheckBox* m_chkVencidas;
    wxCheckBox* m_chkPedidos;

    void VerPedidos(int linha);

    static wxString Nome(const ClassConsultaFinanceira::Previsto& periodo);
};
