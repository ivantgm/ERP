#pragma once

#include "ClassCadastro.h"
#include "DateTextCtrl.h"
#include "FrameBasico.h"
#include "Grid.h"
#include <memory>

// Base das pesquisas: procura os registros de um layout (ver ClassCadastro) para o
// usuario escolher um. Serve ao Localizar dos cadastros e aos lookups; nao depende
// de nenhum dos dois.
//
// Abre vazia, e so vai ao banco quando o usuario pesquisa, com Enter ou no botao. Sem
// nada digitado, traz todos os registros. Depois disso, outro Enter escolhe o registro.
// O resultado vem em paginas, cada uma lida so quando o usuario pede, com os botoes
// Anterior e Proxima ou com Page Up e Page Down. O tamanho dela pode mudar, mas
// volta ao padrao cada vez que a tela abre.
// A ordem pode ser escolhida pelo usuario (FrameOrdenacao), e fica no ClassRegistro. Se a
// estrutura do layout tem a "ordem", vale sempre ela, e o botao Ordenar nao aparece.
// As ultimas pesquisas ficam na lista do campo, e a mais nova ja vem nele.
// Se nada for encontrado, avisa quando o texto e de um registro excluido.
//
// Toda pesquisa deriva dela, com o nome FramePesquisaX, e fica so com o que for
// especifico.
class FramePesquisa : public FrameBasico<wxDialog>
{
public:
    // Lanca ERPException se o layout nao puder ser usado.
    FramePesquisa(wxWindow* parent, const wxString& layout, std::shared_ptr<ClassDatabase> database);

    // Mostra a janela. Devolve wxID_OK se um registro foi escolhido. Lanca
    // ERPException se ainda nao houver nenhum ou se a leitura falhar.
    int ShowModal(void) override;
    // Abre ja com o resultado deste texto.
    int ShowModal(const wxString& texto);
    // Abre ja com todos, para uma pesquisa que so mostra parte dos registros (ver Filtrar()).
    int ShowModalTodos(void);

    // Procura sem mostrar a janela. Se houver um so registro com o texto, fica com ele,
    // como se a pessoa tivesse escolhido, e devolve true.
    bool ProcurarUnico(const wxString& texto);

    // So mostra os registros com este valor na coluna. Chame antes de ShowModal().
    void Filtrar(const ClassCadastro::Filtrado& filtrado) { cadastro.Filtrar(filtrado); }
    void FiltrarTodos(const std::vector<ClassCadastro::Filtrado>& filtrados) { cadastro.Filtrar(filtrados); } // os que atendem a todos

    // Chave do registro escolhido.
    const wxString& Chave(void) const { return chave; }

    // true se ele esta excluido, e o usuario pediu para restaurar. Quem abriu a
    // pesquisa e que restaura.
    bool Excluido(void) const { return excluido; }

    // Le o registro escolhido, para um lookup. Se ele esta excluido, restaura antes.
    ClassCadastro::Json LerEscolhido(void) { return excluido ? cadastro.Restaurar(chave) : cadastro.Ler(chave); }

protected:
    // Registros com o texto, como em ClassCadastro::Pesquisar(): a chave na primeira
    // coluna e depois as mesmas colunas do layout. A derivada pode trocar, para
    // mostrar so alguns.
    virtual DataSet Buscar(const wxString& texto, int pular, int quantidade, const std::vector<OrdemCampo>& ordem);

    ClassCadastro& Cadastro(void) { return cadastro; }
    std::shared_ptr<ClassDatabase> Database(void) const { return database; }

    // ---- Para uma consulta que nao mostra os registros de um layout, como a do saldo do estoque.
    // Troque tambem Buscar().

    // Nome e titulo das colunas de Buscar().
    virtual std::vector<DataSet::Coluna> Colunas(void) const { return cadastro.Colunas(); }
    // false avisa que ainda nao ha registros, em vez de abrir.
    virtual bool TemRegistros(void) { return cadastro.TemRegistros(); }
    // Aviso de que o texto e de um registro excluido, com o botao para restaurar;
    // se nao for, diz que nada foi encontrado.
    virtual wxString ProcurarExcluido(const wxString& texto);
    // Enter, dois cliques ou o botao Selecionar no registro do cursor.
    virtual void Escolher(void);
    int LinhaAtual(void) const; // -1 se nao houver
    wxString Celula(int linha, const wxString& coluna) const;
    // Com a pagina ja no Tabela(), para pintar as linhas.
    virtual void AoMostrar(void) {}
    void SetRotuloEscolher(const wxString& rotulo) { m_btnOk->SetLabel(rotulo); }
    // Controle a mais, criado com a pesquisa como pai, em uma linha embaixo do texto procurado.
    void AdicionarFiltro(wxWindow* controle);
    // Rotulo e data do comeco e do fim de um periodo. Enter neles procura de novo.
    void AdicionarPeriodo(void);
    // Data em ISO, ou vazia. Lanca ERPException se uma for invalida, ou se o comeco for depois do fim.
    struct Periodo { wxString de, ate; };
    Periodo LerPeriodo(void) const;
    void SetPeriodo(const wxDateTime& de, const wxDateTime& ate);
    // Procura de novo o mesmo texto, se ja tinha procurado.
    void Repetir(void);

    // ---- Para uma consulta que fica aberta, sem ShowModal(), e age nos registros da tabela, como o manifesto.
    // Chame no fim do construtor dela. Lanca ERPException se nao houver registros.
    void Preparar(void);
    Grid* Tabela(void) const { return m_grid; }
    // Le de novo a pagina da tela, e volta para o mesmo registro. Se ainda nao procurou, traz todos.
    void Atualizar(void);

private:
    std::shared_ptr<ClassDatabase> database;
    ClassCadastro cadastro;
    wxString procurado; // texto do resultado que esta na lista
    bool pesquisou = false;
    std::vector<OrdemCampo> ordem;       // escolhida, para a proxima pesquisa; vazia = padrao
    std::vector<OrdemCampo> ordem_atual; // do resultado que esta no grid
    int pagina = 0;     // a primeira e 0
    int por_pagina = 0; // linhas
    bool lista_aberta = false; // a do campo de pesquisa
    wxString chave;
    wxString chave_excluida; // do registro do aviso
    bool excluido = false;
    wxComboBox* m_cboFiltro;
    wxButton* m_btnPesquisar;
    Grid* m_grid;
    wxStaticText* m_lblAviso;
    wxButton* m_btnRestaurar;
    wxButton* m_btnAnterior;
    wxButton* m_btnProxima;
    wxStaticText* m_lblPagina;
    wxChoice* m_choPorPagina;
    wxButton* m_btnOk;
    wxBoxSizer* m_filtros; // de AdicionarFiltro()
    DateTextCtrl* m_txtDe = nullptr; // de AdicionarPeriodo()
    DateTextCtrl* m_txtAte = nullptr;

    void Procurar(void); // o que esta no campo, sem guardar nas ultimas pesquisas
    void MostrarRecentes(const std::vector<wxString>& recentes);
    void Pesquisar(void);
    void MudarPorPagina(void);
    wxString CaminhoRegistro(void) const;
    void LerOrdem(void);
    void Ordenar(void);
    void IrPara(int nova); // le e mostra uma pagina do texto procurado
    void Mostrar(DataSet dados);
    void Avisar(const wxString& aviso);
    bool TeclaDePagina(int tecla);
    void OnTeclaFiltro(wxKeyEvent& event);
    void OnTeclaGrid(wxKeyEvent& event);
};
