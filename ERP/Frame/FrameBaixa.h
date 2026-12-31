#pragma once

#include "ClassConciliacao.h"
#include "DateTextCtrl.h"
#include "FrameBasico.h"
#include <wx/grid.h>
#include <memory>
#include <optional>
#include <set>
#include <vector>

// Paga ou recebe uma ou varias contas, no total ou em parte, em uma ou mais formas de pagamento.
// Todas as contas sao a pagar, ou todas a receber.
//
// O valor da ultima forma de pagamento acompanha o que falta, e a data dela, os dias para o credito
// da forma, ate a pessoa digitar outro.
//
// A partir de uma linha do extrato do banco, a conta corrente, a data e o valor sao os dela, e a baixa ja
// fica conciliada.
class FrameBaixa : public FrameBasico<wxDialog>
{
public:
    // Lanca ERPException se alguma das contas ja foi paga ou excluida.
    FrameBaixa(wxWindow* parent, std::shared_ptr<ClassDatabase> database, bool pagar, const std::vector<wxString>& ids,
        const std::optional<ClassConciliacao::Linha>& linha_banco = {});

private:
    struct Forma
    {
        wxString id;
        wxString conta; // a sugerida
        int dias = 0;   // para o credito
    };
    struct Linha // uma forma de pagamento da baixa
    {
        wxChoice* forma;
        wxChoice* conta;
        DateTextCtrl* data;
        wxTextCtrl* valor;
        wxButton* tirar;
        bool data_digitada = false;
        bool valor_digitado = false;
    };
    std::shared_ptr<ClassDatabase> database;
    ClassFinanceiro financeiro;
    const bool pagar;
    const std::optional<ClassConciliacao::Linha> linha_banco;
    std::vector<ClassFinanceiro::TituloBaixa> titulos;
    std::vector<Forma> formas;    // na ordem de nomes_formas
    std::vector<wxString> contas; // na ordem de nomes_contas; so as que servem a todas as empresas
    wxArrayString nomes_formas;
    wxArrayString nomes_contas;
    std::set<wxString> empresas; // das contas escolhidas
    wxString forma_padrao; // a que ja estava nas contas escolhidas, se for a mesma em todas
    wxString conta_padrao; // a conta corrente, do mesmo jeito
    std::vector<std::unique_ptr<Linha>> linhas;
    DateTextCtrl* m_txtData;
    wxTextCtrl* m_txtDocumento;
    wxTextCtrl* m_txtHistorico;
    wxGrid* m_grid;
    wxFlexGridSizer* m_sizerFormas;
    wxButton* m_btnOutra;
    wxStaticText* m_lblTotal;

    void LerTitulos(const std::vector<wxString>& ids);
    void LerFormasEContas(void);
    void MostrarTitulo(int linha);
    void Mudar(int linha, int coluna, const wxString& texto); // lanca ERPException
    void IncluirLinha(void);
    void UsarLinhaDoBanco(void);
    void TirarLinha(Linha* linha);
    void SugerirConta(Linha& linha);
    void SugerirData(Linha& linha);
    void Somar(void); // acerta a ultima forma e o texto do total
    Decimal Total(void) const;
    ClassFinanceiro::Baixa LerTela(void) const; // lanca ERPException
    void OnMudando(wxGridEvent& event);
    void OnTecla(wxKeyEvent& event);
    void OnOk(wxCommandEvent& event);
};
