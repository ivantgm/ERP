#pragma once

#include "ClassDatabase.h"
#include <wx/wx.h>
#include <wx/artprov.h>
#include <wx/grid.h>
#include <functional>
#include <vector>

// Coluna de um Grid e o que o usuario mudou nela.
struct ColunaGrid
{
    wxString nome;     // identifica a coluna; nao aparece
    wxString original; // titulo de fabrica
    wxString titulo;   // o que o usuario deu; vazio = original
    bool visivel = true;
    int largura = 0;   // em DIP, a que o usuario arrastou; 0 = automatica
    int indice = 0;    // no wxGrid, que nao muda com a posicao
};

// Tabela de todas as telas: um wxGrid so para leitura com um painel embaixo, onde
// ficam os botoes que valem para qualquer uma (salvar em TXT, copiar e colunas), e
// outro em cima, para os que mudam os registros (novo, editar, excluir). O de cima
// so aparece na tela que poe algum botao nele.
// Funcao nova para as tabelas entra aqui, e nao nas telas.
//
// Os paineis nao cabem dentro do wxGrid, que rola tudo o que tem dentro. Por isso o Grid
// cria uma janela com tudo, e e ela, Janela(), que vai no sizer ou no splitter.
//
// Salvar e copiar usam as colunas como estao na tela, e so as linhas selecionadas,
// se houver.
class Grid : public wxGrid
{
public:
    explicit Grid(wxWindow* parent);

    wxWindow* Janela(void) const { return GetParent(); }

    // Troca o conteudo. As colunas ajustadas sao reconhecidas pelo nome: as que nao
    // existem mais sao ignoradas, e as novas aparecem no lugar delas.
    void SetDados(const DataSet& dataset);
    void AlterarLinha(int linha, const std::vector<wxString>& valores);
    void Limpar(void); // tira as linhas

    // Onde guardar o ajuste das colunas (as visiveis, a ordem, o titulo e a largura), no ClassRegistro. Sem isso, ele vale so
    // enquanto a tela estiver aberta e a consulta tiver as mesmas colunas.
    void SetRegistro(const wxString& caminho);

    // Botoes que toda tabela tem. A tela oculta os que nao fazem sentido nela:
    //   m_grid->MostrarBotao(Grid::Botao::Colunas, false);
    // Oculto, o botao nao ocupa lugar nem responde ao atalho, e sem nenhum botao o
    // painel em que ele estava some.
    enum class Painel { EmCima, Embaixo };
    enum class Botao { SalvarTXT, Copiar, Colunas };
    void MostrarBotao(Botao botao, bool mostrar);
    void MostrarBotao(wxButton* botao, bool mostrar); // de AdicionarBotao()

    // Botao a mais em um dos paineis, que so aparece na tela que o adicionou. A falha da funcao e
    // mostrada, e o foco volta para a tabela. Sem icone, ele fica do tamanho do texto.
    wxButton* AdicionarBotao(const wxString& rotulo, const wxArtID& icone, std::function<void(void)> funcao,
        Painel painel = Painel::Embaixo);

    // Titulo como esta na tela, de uma coluna pelo nome dela.
    wxString Titulo(const wxString& nome) const;

    // Nome sugerido ao salvar, sem a extensao.
    void SetNomeArquivo(const wxString& nome) { nome_arquivo = nome; }

    // Textos com a soma de algumas colunas, pelo nome delas, a direita no painel de baixo. Quem
    // calcula e a tela. Vazio tira.
    struct Soma
    {
        wxString coluna;
        wxString texto;
    };
    void SetSomas(const std::vector<Soma>& somas);

    // Leva o cursor para a linha, sem mudar de coluna, e marca a celula dele.
    void Marcar(int linha);
    // As que tem alguma celula selecionada ou, sem selecao, a do cursor. Na ordem da tela.
    std::vector<int> LinhasEscolhidas(void) const;

private:
    std::vector<ColunaGrid> colunas; // na ordem dos dados
    std::vector<ColunaGrid> ajustes; // na ordem da tela; vazio = de fabrica
    wxString registro;
    wxString nome_arquivo = "tabela";
    wxPanel* m_painelCima;
    wxPanel* m_painel;
    wxButton* m_btnSalvar;
    wxButton* m_btnCopiar;
    wxButton* m_btnColunas;
    wxStaticText* m_lblSomas;
    std::vector<Soma> somas;

    std::vector<ColunaGrid> ColunasNaOrdem(void) const;
    void MostrarTodas(void);
    void AplicarAjustes(void);
    void LerAjustes(void);
    void GravarAjustes(void);
    void AtualizarBotoes(void);
    void MostrarSomas(void);
    void Executar(const std::function<void(void)>& acao); // mostra a falha, se houver
    bool DesfazerMarca(void); // devolve se havia
    void SalvarTXT(void);
    void Copiar(void);
    void AjustarColunas(void);
    void GuardarLargura(int indice);
};
