#pragma once

#include "TextCtrl.h"
#include <functional>
#include <string>
#include <vector>

// Campo que aponta para um registro de outro cadastro: um edit para cada campo dele que a
// tela pedir, e os botoes Pesquisar e Cadastro, so com imagem. O Tab passa pelos edits em
// que se digita e nao pelos botoes, que no teclado sao F3 e F2, com o foco em um dos edits.
//
// - Uso::Chave: procura exatamente o que foi digitado, e avisa se nao existir;
// - Uso::Pesquisa: pesquisa sem mostrar a janela. Se achar um so, fica com ele; se nao, a
//   janela abre com o resultado, para a pessoa escolher;
// - Uso::Leitura: so mostra o campo;
// - apagar um dos edits esvazia o campo todo;
// - Cadastro abre no registro atual e, ao fechar, o que estiver nele vem para o campo.
//
// A busca acontece no Enter, ou quando o foco vai para outro controle da "area". Fora dela,
// como no botao Gravar, quem usa a classe chama Resolver().
//
// Nao acessa o banco nem conhece os cadastros: quem cria informa as funcoes.
class Lookup : public wxPanel, public JSONCtrl
{
public:
    enum class Uso { Chave, Pesquisa, Leitura };

    struct Edit
    {
        std::string campo; // nome no registro
        wxString nome;     // aparece no edit vazio e na dica
        Uso uso;
        int largura;       // em caracteres; 0 ocupa o espaco que sobrar
        TextCtrl* controle = nullptr;
    };

    // Todas informam falha por ERPException.
    struct Funcoes
    {
        std::function<wxString(const std::string& campo, const Json& valor)> texto;       // de um edit
        std::function<Json(const std::string& campo, const wxString& codigo)> ler;        // falha se nao existir
        // Com "mostrar" a janela sempre abre. Devolve false se a pessoa desistir.
        std::function<bool(const wxString& texto, bool mostrar, Json& valor)> pesquisar;
        std::function<bool(Json& valor)> cadastrar;           // false se nao houver registro ao fechar
    };

    Lookup(wxWindow* parent, wxWindow* area, const Campo& campo, const std::vector<Edit>& edits,
        const Json& valor, const Json& vazio, Funcoes funcoes);
    // Os edits, conforme o atributo "lookup" dos campos dele (ver ClassEstrutura).
    static std::vector<Edit> EditsDaEstrutura(const Json& no);
    // Os campos em um texto so, sem a chave nem os vazios, como em: Campinas - SP.
    static wxString TextoDaCelula(const Json& valor, const Json& no);

    const std::vector<Edit>& Edits(void) const { return edits; }

    // O registro escolhido. Nao conta o que foi digitado e ainda nao foi procurado.
    const Json& Valor(void) const { return valor; }
    void SetValor(const Json& novo); // nao chama ao_alterar
    void Preencher(const Json& novo) override { SetValor(novo); }
    void Limpar(void) override { SetValor(vazio); }
    bool Vazio(void) const override;
    bool Mudou(void) const override { return valor != Gravado(); }
    void Conferir(void) const override; // se nao ha nada digitado sem procurar

    wxWindow* Janela(void) override { return this; }
    int Largura(void) const override;

    bool Pendente(void) const { return pendente >= 0; }
    // Procura o que foi digitado. Lanca ERPException se nao ficar com um registro.
    void Resolver(void) override;

    void PermitirEdicao(bool permitir) override; // sem ela, os textos ainda podem ser copiados

    void SetFocus(void) override;

protected:
    Json Ler(void) const override { return valor; }

private:
    wxWindow* area;
    Json valor;
    const Json vazio;
    const Funcoes funcoes;
    std::vector<Edit> edits;
    wxBitmapButton* m_btnPesquisar;
    wxBitmapButton* m_btnCadastro;
    int pendente = -1; // o edit digitado e ainda nao procurado
    bool edicao = true;
    bool ocupado = false; // com uma janela ou mensagem aberta

    wxBitmapButton* CriarBotao(const char* imagem, const wxString& dica, void (Lookup::* acao)(void));
    void Escolher(const Json& novo);
    bool Procurar(void); // false se a pessoa desistir
    void ProcurarDigitado(void);
    void Pesquisar(void);
    void Cadastrar(void);
    int EditDaPesquisa(void) const; // o primeiro que pesquisa ou, sem nenhum, o primeiro
    void Focar(int indice);
    // Mostra a falha e devolve o foco ao edit.
    void Executar(int indice, const std::function<void(void)>& acao);
    void AoDigitar(int indice);
    void OnSair(wxFocusEvent& event);
    void OnTecla(wxKeyEvent& event);
};
