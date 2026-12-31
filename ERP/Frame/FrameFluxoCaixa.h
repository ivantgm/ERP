#pragma once

#include "FrameConsulta.h"

// Fluxo de caixa previsto: o saldo das contas correntes hoje e o que ha para receber e pagar, por dia, semana ou mes.
class FrameFluxoCaixa : public FrameConsulta
{
public:
    FrameFluxoCaixa(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    DataSet Consultar(void) override;
    Lista Lancamentos(int linha) const override;

private:
    ClassConsultaFinanceira::Fluxo fluxo; // o da tabela
    wxString empresa; // idem
    EmpresaChoice* m_choEmpresa;
    DateTextCtrl* m_txtAte;
    wxChoice* m_choAgrupar;
    wxCheckBox* m_chkVencidas;

    static wxString Nome(const ClassConsultaFinanceira::Previsto& periodo);
};
