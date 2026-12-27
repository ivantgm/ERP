#pragma once

#include <wx/wx.h> // antes do json, porque configura os avisos do CRT
#include <nlohmann/json.hpp>
#include <wx/weakref.h>
#include "JSONCtrl.h"
#include <functional>
#include <map>
#include <string>
#include <vector>

class FrameJson;
class wxNotebook;
class Grid;
class Miniatura;
struct DataSet;
class wxScrolledWindow;

// Painel com o formulario montado a partir de um JSON:
// - cada campo vira o controle do tipo dele, sempre uma classe derivada de JSONCtrl;
// - objeto vira uma aba, com o formulario dele dentro;
// - lista vira uma aba com tabela; duplo clique em um item que e objeto abre
//   o formulario dele em uma FrameJson, uma so para cada item;
// - null e lista vazia nao aparecem.
// Se a estrutura descreve os itens de uma lista, ela aparece mesmo vazia, com os botoes
// Novo, Editar e Excluir em cima dela. A "ordem", a "soma" e o "acumular" da estrutura valem para
// a tabela; os dados continuam na ordem em que estavam.
//
// Com uma estrutura (ver ClassEstrutura), usa o caption no lugar do nome do campo
// e respeita tipo, mascara, caixa, precisao, tamanhos, opcoes, requerido e se e
// editavel. Campo null, nesse caso, aparece vazio. O valor de um campo com mascara
// sai sem os sinais dela, a nao ser que ja estivesse com eles nos dados.
//
// Um campo do tipo arquivo so mostra o tamanho dele, com os botoes Escolher e Remover. A lista
// com um campo do tipo imagem mostra, ao lado da tabela, a do item do cursor, e tem o botao
// Incluir Arquivos, que faz um item de cada um. Com "posicao", a lista tem Subir e Descer.
//
// F1 mostra o hint do campo que esta com o foco, com o botao Mais ajuda, e Ctrl+Shift+F1 copia o caminho dele.
// Enter em um campo com "busca" vai para o proximo, e preenche os outros.
//
// O painel trabalha em uma copia dos dados. Salvar um item atualiza essa copia e
// a tabela; quem usa o painel recebe tudo por LerDados(). Por isso, fechar a
// janela sem salvar descarta tambem o que foi salvo nos itens abertos por ela.
class PanelJson : public wxPanel
{
public:
    // ordered_json mantem os campos na ordem do arquivo.
    using Json = nlohmann::ordered_json;

    // O que os campos lookup precisam (ver Lookup). Recebem a janela em que o campo esta e
    // ele na estrutura. Falham por ERPException.
    struct FuncoesLookup
    {
        std::function<Json(const Json& no, const std::string& campo, const wxString& codigo)> ler;
        std::function<bool(wxWindow* janela, const Json& no, const wxString& texto, bool mostrar, Json& valor)> pesquisar;
        std::function<bool(wxWindow* janela, const Json& no, Json& valor)> cadastrar;
    };

    // Faz a "busca" de um campo (ver ClassEstrutura). Recebe o objeto em que ele esta, na
    // estrutura, e devolve os valores para os outros campos dele. Falha por ERPException.
    using FuncaoBuscar = std::function<Json(const Json& no, const std::string& campo, const wxString& valor)>;
    // Vale tambem para os itens que forem abertos.
    void SetBuscar(FuncaoBuscar funcao) { buscar = std::move(funcao); }

    // Busca no banco o conteudo das imagens. Vale tambem para os itens que forem abertos.
    void SetLerArquivo(JSONCtrl::FuncaoLerArquivo funcao);

    // titulo da nome a tabela quando os dados sao uma lista. Lanca ERPException
    // se eles nao forem um objeto nem uma lista.
    // estrutura descreve estes dados; null abre sem ela.
    // Sem as funcoes de lookup, um deles aparece como um objeto qualquer.
    PanelJson(wxWindow* parent, const wxString& titulo, const Json& dados, const Json& estrutura,
        FuncoesLookup lookups = {});
    ~PanelJson(void) override;

    // Dados com o que foi digitado. Lanca ERPException se um campo de numero
    // for invalido ou se um item aberto tiver alteracao sem salvar.
    const Json& LerDados(void);

    // Chama a funcao a cada alteracao nos campos ou em um item da tabela.
    void AoAlterar(std::function<void(void)> funcao) { ao_alterar = std::move(funcao); }

    // Chama a funcao quando o foco sai de um campo, com o caminho dele. O foco ainda esta
    // mudando: use CallAfter() para mostrar uma mensagem.
    void AoSair(std::function<void(const Json::json_pointer&)> funcao) { ao_sair = std::move(funcao); }

    // true se algo mudou aqui ou em um item aberto.
    bool Alterado(void) const;

    // Libera ou bloqueia a digitacao, tambem nos itens abertos. O painel nasce liberado.
    void PermitirEdicao(bool permitir);

    // Esvazia os campos e as tabelas, sem mudar o formulario, e fecha os itens abertos.
    void Limpar(void);

    // Leva o foco ao primeiro campo que pode ser editado. Devolve false se nao houver nenhum.
    bool FocarPrimeiroCampo(void);

    // Aba aberta, das que ficam direto no formulario; -1 se nao houver.
    int Aba(void) const;
    void SetAba(int aba);
    // Leva o foco a este campo, ou a tabela desta lista, se estiver no formulario.
    void FocarCampo(const Json::json_pointer& caminho);

    // Valor como esta na tela, de um campo ou de uma tabela. Lanca ERPException se for invalido.
    Json LerCampo(const Json::json_pointer& caminho);
    // Troca o valor de um campo, como se a pessoa tivesse digitado, mas sem chamar AoAlterar.
    void Preencher(const Json::json_pointer& caminho, const Json& valor);
    // Escolhe a opcao com este valor em um campo do tipo lista fechada, sem chamar AoAlterar.
    void EscolherOpcao(const Json::json_pointer& caminho, const Json& valor);
    // Texto apagado que aparece no campo enquanto ele esta vazio.
    void SetTextoVazio(const Json::json_pointer& caminho, const wxString& texto);

    // Inclui, na lista deste caminho, um item para cada arquivo de imagem. Os que nao servirem
    // ficam de fora, e lanca ERPException com o motivo de cada um.
    void IncluirImagens(const Json::json_pointer& caminho, const wxArrayString& arquivos);

    // Impede a digitacao neste campo, mesmo com a edicao liberada.
    void Bloquear(const Json::json_pointer& caminho);

    // Caminho do campo que esta com o foco: a tabela do banco, se a estrutura
    // tiver, e os niveis do JSON, como em "pessoa.endereco.rua" ou, em uma lista,
    // "pessoa.filhos[].nome". Vazio se nenhum estiver.
    wxString CaminhoDoFoco(void) const;
    // Inicio do caminho dos campos. E a tabela ou, no item de uma lista, o caminho
    // dela, como em "pessoa.filhos[]".
    const wxString& Caminho(void) const { return caminho_base; }
    void SetCaminho(const wxString& caminho) { caminho_base = caminho; }

    // Onde guardar o ajuste das colunas das tabelas (ver Grid::SetRegistro()), tambem
    // nos itens que forem abertos.
    void SetRegistro(const wxString& caminho);

    // Mostra perto da janela o primeiro hint destes nos da estrutura, do campo para
    // a raiz. O Mais ajuda abre a primeira secao do manual entre eles ("ajuda") ou a
    // da tela. Devolve false se nao houver nem hint nem secao.
    static bool MostrarAjuda(wxWindow* janela, const std::vector<const Json*>& nos);

    // Tamanho que mostra o formulario inteiro, sem rolar.
    wxSize TamanhoFormulario(void) const;

    // Deixa a janela do tamanho do formulario, sem passar da tela; o que nao
    // couber rola. "extra" e o espaco dos outros controles da janela.
    void AjustarJanela(wxTopLevelWindow* janela, const wxSize& extra) const;

private:
    struct Campo
    {
        Json* valor;        // nos dados
        JSONCtrl* controle;
        wxString buscado;   // ultimo texto que passou pela "busca"
    };
    struct Tabela
    {
        Json* lista;
        const Json* no; // atributos na estrutura
        wxString nome;
        Grid* grid;
        std::vector<std::string> chaves; // um campo por coluna
        bool coluna_item;                // a primeira coluna mostra o item inteiro
        std::vector<int> ids;            // de cada item, que nao muda com a posicao
        std::vector<wxButton*> botoes;   // que mudam a lista
        std::string padrao;              // campo_padrao
        std::vector<int> linhas;         // o item que esta em cada linha, conforme a "ordem"
        std::string posicao;             // campo com a ordem dos itens, que o programa numera
        std::string imagem;              // campo do tipo imagem; vazio se nao houver
        Miniatura* miniatura = nullptr;  // a imagem do item do cursor
    };

    const Json estrutura;
    Json dados; // campos, tabelas e itens abertos apontam para dentro dele
    bool alterado = false;
    bool edicao = true;
    std::function<void(void)> ao_alterar;
    std::function<void(const Json::json_pointer&)> ao_sair;
    wxScrolledWindow* m_rolagem;
    std::vector<Campo> campos;
    std::vector<Tabela> tabelas;
    wxNotebook* m_abas = nullptr;
    std::map<int, wxWeakRef<FrameJson>> itens_abertos; // pelo id do item
    int proximo_id = 0;
    FuncoesLookup lookups;
    FuncaoBuscar buscar;
    JSONCtrl::FuncaoLerArquivo ler_arquivo;
    struct Ajuda
    {
        const Json* no;   // atributos na estrutura
        wxString caminho; // como em "endereco.rua"
    };
    std::map<const wxWindow*, Ajuda> ajudas; // de cada campo e de cada aba, para o F1
    wxString caminho_base;
    wxString registro; // vazio = nao guarda

    // no sao os atributos na estrutura; prefixo e o caminho ate o objeto, como em "endereco.".
    void CriarCampos(wxWindow* painel, wxSizer* sizer, Json& objeto, const Json& no, const wxString& prefixo);
    void CriarAbas(wxWindow* painel, wxSizer* sizer, Json& objeto, const Json& no, const wxString& prefixo);
    void CriarFormulario(wxWindow* painel, wxSizer* sizer, Json& objeto, const Json& no, const wxString& prefixo);
    void CriarTabela(wxWindow* painel, wxSizer* sizer, Json& lista, const Json& no, const wxString& nome);
    Campo* Procurar(const Json::json_pointer& caminho);
    JSONCtrl* CriarLookup(wxWindow* painel, const JSONCtrl::Campo& campo, const Json& valor);
    void Buscar(const Json& no, const Json::json_pointer& caminho); // "no" e o objeto do campo
    // Ao seguir de um cpf-cnpj ou de uma data invalida para outro campo, avisa e volta para ele.
    void ConferirAoSair(const Json::json_pointer& caminho);

    wxString ComBase(const wxString& caminho) const; // com a tabela do campo na frente
    wxString CaminhoDaTabela(const Tabela& tabela) const; // como em "pessoa.filhos"
    std::vector<wxString> LinhaDaTabela(const Tabela& tabela, const Json& item) const;
    std::vector<FrameJson*> ItensAbertos(void) const;
    bool EhLookup(const Json& no) const;
    void CriarBotoesTabela(size_t indice_tabela);
    void MostrarTabela(size_t indice_tabela, int item); // refaz as linhas e poe o cursor na deste item, ou na primeira
    void AcumularColunas(const Tabela& tabela, DataSet& dataset) const; // inclui as colunas de "acumular"
    std::vector<int> OrdemDosItens(const Tabela& tabela) const;
    int ItemDaLinha(const Tabela& tabela, int linha) const; // -1 se nao houver
    void AbrirItem(size_t indice_tabela, int linha);
    Json ItemNovo(const Tabela& tabela) const;
    void IncluirItem(size_t indice_tabela);
    void ExcluirItem(size_t indice_tabela);
    void EscolherImagens(size_t indice_tabela);
    void IncluirImagens(size_t indice_tabela, const wxArrayString& arquivos);
    void MoverItem(size_t indice_tabela, int linhas); // -1 sobe e 1 desce
    void AcertarPosicoes(Tabela& tabela); // de 1 em diante, com os novos no fim
    void MostrarImagem(const Tabela& tabela, int linha);
    void MostrarItem(size_t indice_tabela, int id, const wxString& titulo, const Json& item);
    void SalvarItem(size_t indice_tabela, int id, const Json& item);
    void MarcarAlterado(void);
    void OnTecla(wxKeyEvent& event);
};
