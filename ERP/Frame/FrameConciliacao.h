#pragma once

#include "ClassConciliacao.h"
#include "DateTextCtrl.h"
#include "FrameBasico.h"
#include "Grid.h"
#include <wx/splitter.h>
#include <memory>

// Conciliacao bancaria de uma conta corrente: em cima, o que esta no extrato do banco, e embaixo, o que
// esta no sistema. O cursor em uma linha do banco escolhe os lancamentos que parecem ser dela ou, nas ja
// conciliadas, os que sao. As regras estao na ClassConciliacao.
class FrameConciliacao : public FrameBasico<wxFrame>
{
public:
    FrameConciliacao(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    wxButton* BotaoEsc(void) const override { return m_btnFecharTela; }

private:
    std::shared_ptr<ClassDatabase> database;
    ClassFinanceiro financeiro;
    ClassConciliacao conciliacao;
    std::vector<wxString> contas; // na ordem da lista
    std::vector<ClassConciliacao::Linha> linhas; // como nas tabelas
    std::vector<ClassConciliacao::Movimento> movimentos;
    std::map<size_t, std::vector<size_t>> pares; // sugeridos ou, nos conciliados, gravados
    bool sem_par = false;    // a linha do banco nao tem um, e a pessoa ainda nao escolheu
    bool escolhendo = false; // e o programa que esta mudando a selecao

    wxChoice* m_choConta;
    DateTextCtrl* m_txtDe;
    DateTextCtrl* m_txtAte;
    wxChoice* m_choMostrar;
    wxCheckBox* m_chkSomar;
    wxSplitterWindow* m_split;
    wxPanel* m_painelBanco;
    wxPanel* m_painelSistema;
    wxStaticText* m_lblBanco;
    wxStaticText* m_lblSistema;
    Grid* m_gridBanco;
    Grid* m_gridSistema;
    std::vector<wxButton*> botoes_a_conciliar;
    wxButton* m_btnDesfazer;
    wxButton* m_btnVoltar;
    wxButton* m_btnMais;
    wxStaticText* m_lblEscolhidos;
    wxStaticText* m_lblSaldos;
    wxTextCtrl* m_txtSaldo;
    wxStaticText* m_lblDiferenca;
    wxStaticText* m_lblFechada;
    wxButton* m_btnFecharTela;

    ClassConciliacao::Situacao Situacao(void) const { return static_cast<ClassConciliacao::Situacao>(m_choMostrar->GetSelection()); }
    wxString Conta(void) const; // lanca ERPException se nenhuma foi escolhida
    static wxString Data(const DateTextCtrl* campo); // em ISO
    static Decimal LerSaldo(const wxString& texto); // pode ser negativo. Lanca ERPException

    void Executar(const std::function<void(void)>& acao); // mostra a falha, se houver
    void Atualizar(void); // le tudo de novo. Lanca ERPException
    void MostrarBotoes(void);
    void MostrarSaldos(void);
    void MostrarDiferenca(void);
    void MostrarPar(void);
    void MostrarEscolhidos(void);

    std::vector<size_t> MovimentosEscolhidos(void) const;
    std::vector<wxString> IdsEscolhidos(void) const; // do sistema. Lanca ERPException se nenhum
    std::vector<wxString> IdsDoBanco(void) const;    // idem
    ClassConciliacao::Linha UmaDoBanco(void) const;  // lanca ERPException se nao for so uma
    void ConferirPermissao(const char* permissao, const wxString& nome) const;
    bool Perguntar(const wxString& pergunta);

    void Importar(void);
    void AceitarSugestoes(void);
    void LancarPelasRegras(void);
    void BaixarConta(void);
    void Lancar(bool transferencia);
    void MostrarMais(void);
    void Conciliar(void);
    void ConciliarSemExtrato(void);
    void Desfazer(void);
    void FecharPeriodo(void);
    void Reabrir(void);
};
