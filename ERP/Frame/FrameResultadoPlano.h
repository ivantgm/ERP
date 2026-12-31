#pragma once

#include "FrameConsulta.h"

// Resultado por plano de contas: as receitas, os custos e as despesas de um periodo, em cada conta do plano e nas de cima.
class FrameResultadoPlano : public FrameConsulta
{
public:
    FrameResultadoPlano(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    DataSet Consultar(void) override;
    Lista Lancamentos(int linha) const override;

private:
    ClassConsultaFinanceira::Filtro filtro; // o da tabela
    std::vector<ClassConsultaFinanceira::Conta> contas; // idem
    std::vector<wxString> centros; // na ordem da lista
    EmpresaChoice* m_choEmpresa;
    DateTextCtrl* m_txtDe;
    DateTextCtrl* m_txtAte;
    wxChoice* m_choData;
    wxChoice* m_choCentro;
    wxChoice* m_choNiveis;
    wxChoice* m_choContas;
};
