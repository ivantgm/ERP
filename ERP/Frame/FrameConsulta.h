#pragma once

#include "ClassConsultaFinanceira.h"
#include "DateTextCtrl.h"
#include "EmpresaChoice.h"
#include "FrameBasico.h"
#include "Grid.h"
#include <memory>

// Base das consultas do financeiro que somam os lancamentos, e por isso nao tem paginas: em cima os filtros, depois um
// resumo e a tabela. Abre vazia, e so vai ao banco quando a pessoa pede. O botao Ver lancamentos, ou dois cliques, mostra
// os que formam a linha (FrameLancamentos).
//
// A derivada cria os filtros com AdicionarFiltro() e, no fim do construtor, chama Montar().
class FrameConsulta : public FrameBasico<wxFrame>
{
protected:
    FrameConsulta(wxWindow* parent, const wxString& titulo, std::shared_ptr<ClassDatabase> database);

    wxButton* BotaoEsc(void) const override { return m_btnFechar; }

    // Le os filtros e o banco. Lanca ERPException.
    virtual DataSet Consultar(void) = 0;
    // Titulo e comando dos lancamentos de uma linha da tabela.
    struct Lista { wxString titulo, sql; };
    virtual Lista Lancamentos(int linha) const = 0;

    // Com o rotulo, se houver. Escolher outra opcao ou teclar Enter em uma data consulta de novo.
    void AdicionarFiltro(const wxString& rotulo, wxWindow* controle);
    void Montar(const wxSize& tamanho); // em DIP
    void SetResumo(const wxString& texto) { resumo = texto; }

    ClassDatabase& Database(void) const { return *database; }
    static wxString Data(const DateTextCtrl* campo); // em ISO; vazia se nao houver
    static wxString Dinheiro(const Decimal& valor);

    const ClassConsultaFinanceira consulta;

private:
    std::shared_ptr<ClassDatabase> database;
    bool consultou = false;
    wxString resumo;
    wxFlexGridSizer* m_filtros;
    wxStaticText* m_lblResumo;
    Grid* m_grid;
    wxButton* m_btnConsultar;
    wxButton* m_btnVer;
    wxButton* m_btnFechar = nullptr;

    void Atualizar(void); // mostra a falha, se houver
    void Repetir(void) { if (consultou) { Atualizar(); } }
    void VerLancamentos(void);
};
