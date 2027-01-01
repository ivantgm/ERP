#pragma once

#include "ClassFinanceiro.h"
#include "FrameBasico.h"
#include <wx/grid.h>
#include <wx/spinctrl.h>
#include <vector>

// Mostra as parcelas de uma conta nova, para a pessoa conferir e mudar os vencimentos e os
// valores antes de gravar. So termina se a soma for igual ao valor da conta.
class FrameParcelas : public FrameBasico<wxDialog>
{
public:
    // Lanca ERPException se o valor nao der para tantas parcelas.
    FrameParcelas(wxWindow* parent, const Decimal& valor, const wxString& vencimento, int quantidade);
    // Ja divididas por uma condicao de pagamento. "origem" diz qual.
    FrameParcelas(wxWindow* parent, const Decimal& valor, const std::vector<ClassParcelas::Parcela>& parcelas, const wxString& origem);

    const std::vector<ClassParcelas::Parcela>& Parcelas(void) const { return parcelas; } // depois do OK

private:
    Decimal valor;
    wxString vencimento;
    int quantidade;
    std::vector<ClassParcelas::Parcela> parcelas;
    wxChoice* m_choIntervalo = nullptr; // so sem a condicao
    wxSpinCtrl* m_spnDias = nullptr;
    wxGrid* m_grid;
    wxStaticText* m_lblSoma;

    void CriarTela(wxSizer* topo);
    void Dividir(void);
    void Mostrar(int linha);
    void Somar(void);
    void Mudar(int linha, int coluna, const wxString& texto); // lanca ERPException
    Decimal Soma(void) const;
    void OnTecla(wxKeyEvent& event);
    void OnMudando(wxGridEvent& event);
    void OnOk(wxCommandEvent& event);
};
