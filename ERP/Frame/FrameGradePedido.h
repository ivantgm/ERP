#pragma once

#include "ClassGradePedido.h"
#include "FrameBasico.h"
#include "LookupChoice.h"
#include <wx/grid.h>
#include <map>
#include <memory>

// Tabela com uma opcao da familia nas linhas e outra nas colunas, como cor e tamanho, para digitar as quantidades do pedido de
// compra (ver ClassGradePedido). Se a familia tiver tres opcoes, a que sobra e escolhida em cima.
//
// O Tab anda pelas celulas que tem produto, muda de linha no fim de cada uma e, depois da ultima, vai para o Confirmar. O
// Shift+Tab faz o caminho de volta.
//
// Da para passar por varias familias antes de confirmar. So muda o JSON do pedido, e quem grava e a tela dele.
class FrameGradePedido : public FrameBasico<wxDialog>
{
public:
    using Json = ClassGradePedido::Json;

    // "produto" e o do item do cursor, para comecar na familia dele, ou vazio. Lanca ERPException se faltar o fornecedor.
    FrameGradePedido(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const ClassCadastro& cadastro, const Json& pedido, const wxString& produto);

    const Json& Itens(void) const { return pedido.at("itens"); } // ja com as quantidades, depois do OK

private:
    struct Estado // de cada familia que foi aberta
    {
        ClassGradePedido::Familia familia;
        std::map<wxString, ClassGradePedido::NoPedido> antes; // de cada produto
        std::map<wxString, Decimal> quantidades;
        wxString valor; // como foi digitado
        size_t linhas = 0, colunas = 1, outra = 2; // opcao de cada lugar
        size_t valor_da_outra = 0;
    };
    ClassGradePedido grade;
    const ClassCadastro& cadastro;
    Json pedido;
    std::map<wxString, Estado> estados; // pelo id da familia
    wxString atual; // id da familia, ou vazio
    std::map<wxString, wxString> descricoes; // dos produtos pelos quais o cursor passou

    bool recusou = false; // a ultima quantidade digitada

    LookupChoice* m_choFamilia;
    wxStaticText* m_lblLinhas;
    wxChoice* m_choLinhas;
    wxStaticText* m_lblColunas;
    wxChoice* m_choColunas;
    wxStaticText* m_lblOutra;
    wxChoice* m_choOutra;
    wxTextCtrl* m_txtValor;
    wxGrid* m_grid;
    wxStaticText* m_lblProduto;
    wxStaticText* m_lblAviso;
    wxStaticText* m_lblResumo;

    Estado& Agora(void) { return estados.at(atual); }
    const ClassGradePedido::Produto* ProdutoEm(int linha, int coluna); // ou nullptr
    std::vector<ClassGradePedido::Mudanca> Mudancas(const Estado& estado) const;
    void TrocarFamilia(void);
    void MostrarOpcoes(void);
    void TrocarLugar(size_t Estado::* lugar, int opcao); // a que estava nele vai para o da outra
    void Montar(void); // a tabela
    void Somar(void);
    void MostrarProduto(int linha, int coluna);
    void OnMudando(wxGridEvent& event);
    void OnTab(wxGridEvent& event);
    void OnTecla(wxKeyEvent& event);
    void OnOk(wxCommandEvent& event);
};
