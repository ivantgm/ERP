#pragma once

#include "FrameBasico.h"
#include "ClassEstrutura.h"
#include <wx/grid.h>
#include <memory>

// Ajuda a criar o JSON de estrutura de um JSON de dados. Mostra uma linha para
// cada campo encontrado, ja com sugestoes, e embaixo as opcoes e o destino no
// banco do campo selecionado. O arquivo de dados nunca e alterado.
class FrameEstrutura : public FrameBasico<wxFrame>
{
public:
    using Json = ClassEstrutura::Json;

    // Se o arquivo de estrutura ja existir, continua a partir dele. O banco so
    // serve para oferecer as tabelas e colunas que ja existem.
    FrameEstrutura(wxWindow* parent, const wxString& arquivo_dados, const Json& dados,
        std::shared_ptr<ClassDatabase> database);
    const wxString& ArquivoDados(void) const { return arquivo_dados; }
    void SetDatabase(std::shared_ptr<ClassDatabase> database);

private:
    // Atributo de "banco" ou de "opcoes_tabela" editado embaixo.
    struct Atributo
    {
        std::string nome;
        wxComboBox* combo;
    };

    wxString arquivo_dados;
    ClassEstrutura estrutura;
    std::shared_ptr<ClassDatabase> database;
    std::vector<TabelaInfo> tabelas;
    std::vector<Atributo> atributos;        // de "banco"
    std::vector<Atributo> atributos_opcoes; // de "opcoes_tabela"
    bool alterado = false;
    int linha_atual = 0;

    wxGrid* m_grid;
    wxStaticText* m_lblOpcoes;
    wxStaticText* m_lblHint;
    wxTextCtrl* m_txtHint;
    wxTextCtrl* m_txtAjuda;
    wxTextCtrl* m_txtOpcoes;
    wxButton* m_btnValores;
    wxChoice* m_cmbGravar;
    wxStaticText* m_lblBanco;
    wxButton* m_btnSubir;
    wxButton* m_btnDescer;
    wxButton* m_btnSalvar;

    void CriarGrid(wxWindow* painel);
    wxSizer* CriarOpcoes(wxWindow* painel);
    wxSizer* CriarBanco(wxWindow* painel);

    void MostrarLinha(int linha);
    void MostrarLinhas(void);
    void HabilitarMover(void);
    void Mover(int passo); // o campo de um lookup
    void MostrarHint(void);
    void MostrarOpcoes(void);
    void HabilitarOpcoes(void);
    void PreencherOpcoes(void);
    void LerOpcoes(void);

    void LerTabelas(void);
    wxArrayString Tabelas(void) const;
    wxArrayString Colunas(const wxString& tabela) const;
    wxArrayString Sugestoes(const std::string& atributo) const;
    wxString ResumoBanco(int linha) const;
    void MostrarBanco(void);
    void AtualizarBancoNoGrid(void);
    void MarcarAlterado(bool alterado);

    void OnCelulaAlterada(wxGridEvent& event);
    void OnGravarAlterado(wxCommandEvent& event);
    void OnAtributoAlterado(const Atributo& atributo);
    void OnTabelaOpcoesAlterada(const Atributo& atributo);
    void OnPreencherColunas(wxCommandEvent& event);
    void OnSalvar(wxCommandEvent& event);
    void OnFecharJanela(wxCloseEvent& event);
};
