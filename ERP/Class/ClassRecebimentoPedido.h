#pragma once

#include "ClassPedidoCompra.h"
#include <map>
#include <set>
#include <vector>

// O recebimento dos pedidos de compra pelas entradas de compra.
//
// Cada linha de compra_item_pedido diz quanto de um item da entrada e de um item do pedido, na unidade do produto: o pedido
// pode ser em caixas, e a nota, em unidades. Um item da entrada pode atender varios pedidos, e um pedido, chegar em varias.
//
// O saldo do pedido nunca e gravado: e o que foi pedido, menos o cancelado e o recebido nas entradas efetivadas, sem o que foi
// devolvido para o fornecedor repor (quantidade_devolvida, das devolucoes efetivadas). O que esta
// ligado a uma entrada ainda nao efetivada fica reservado para ela. A situacao do pedido acompanha o saldo.
//
// No JSON da entrada, a ligacao fica no campo "ligacao" do item, que nao e gravado na compra: "7:100|34=60;40=40" quer dizer
// que, das 100 unidades do produto 7, 60 sao do item 34 de um pedido e 40 do item 40. Vazio, ninguem decidiu ainda.
class ClassRecebimentoPedido
{
public:
    using Json = ClassPedidoCompra::Json;

    explicit ClassRecebimentoPedido(ClassDatabase& database) : database(database) {}

    struct Item // de um pedido, com as quantidades na unidade do produto
    {
        wxString id, pedido, posicao, descricao, produto, unidade;
        wxString situacao, empresa, fornecedor; // do pedido
        wxString entrega; // a proxima, em ISO. Vazia se ninguem sabe
        Decimal fator, pedida, cancelada;
        Decimal recebida; // ja sem a devolvida
        Decimal devolvida; // para o fornecedor repor
        Decimal reservada; // em entradas ainda nao efetivadas
        bool excluido = false;

        struct Entrega
        {
            wxString data; // em ISO
            Decimal quantidade;
        };
        std::vector<Entrega> programadas; // em ordem
        wxString entrega_geral; // do item ou do pedido

        Decimal Chegou(void) const { return recebida + devolvida; }
        Decimal Saldo(void) const; // o que ainda vai chegar
        Decimal Disponivel(void) const; // o saldo, menos o reservado
        bool Aberto(void) const { return !excluido && (situacao == "E" || situacao == "P"); }
    };
    struct Ligacao
    {
        wxString item; // do pedido
        Decimal quantidade;
    };
    static wxString Mostrar(const Decimal& quantidade);

    // ---- Ligar

    static std::vector<Ligacao> Ligacoes(const Json& item); // de um item da entrada
    void Ligar(Json& item, const std::vector<Ligacao>& ligacoes) const;
    // O que esta gravado, para os itens de uma entrada que ja tem id.
    void Completar(Json& compra) const;
    // Os itens com algo a receber, dos pedidos abertos da mesma empresa e fornecedor. Da entrega mais antiga para a mais nova. O
    // que esta reservado para esta entrada conta como disponivel.
    std::vector<Item> Abertos(const Json& compra) const;
    // Liga o que ninguem decidiu, ou tudo, ao que deve chegar antes.
    void Distribuir(Json& compra, bool tudo) const;
    // Depois de mudar a empresa, o fornecedor ou um item: desfaz a ligacao que deixou de valer e acompanha a quantidade.
    void Acertar(Json& compra) const;
    // O pedido que a nota cita em cada item (xPed e nItemPed), no que ninguem decidiu. "avisos" diz o que nao deu para ligar.
    void LigarPelaNota(Json& compra, const std::vector<std::pair<wxString, wxString>>& citados, std::vector<wxString>& avisos) const;
    // Os pedidos abertos com algum produto desta entrada que ainda nao foi ligado.
    std::vector<wxString> PedidosPossiveis(const Json& compra) const;

    void Conferir(const Json& compra) const; // lanca CampoException
    // Na transacao que gravou a entrada. "ligada" e a da tela, com as mesmas posicoes.
    void Gravar(const Json& gravada, const Json& ligada);

    // ---- Comparar

    // O que a nota tem de diferente do que foi pedido, acima das tolerancias da empresa. Compra sem pedido nao tem diferenca.
    std::vector<wxString> Diferencas(const Json& compra) const;
    bool ExigePermissao(const Json& compra) const; // a empresa nao aceita as diferencas de qualquer um

    // ---- Efetivar

    struct Recebimento // de uma linha de compra_item_pedido
    {
        wxString id, item;
        Decimal quantidade;
        bool operator==(const Recebimento& outro) const { return id == outro.id && item == outro.item && quantidade == outro.quantidade; }
    };
    // "entrada" tem a quantidade que entra, que pode ser a da conferencia. "textos" diz como fica cada item dos pedidos, e
    // "pendencias", o que impede.
    std::vector<Recebimento> Preparar(const Json& compra, const Json& entrada, std::vector<wxString>& textos, std::vector<wxString>& pendencias) const;
    void Prender(const wxString& compra); // os pedidos dela, ate o fim da transacao
    void Receber(const wxString& compra, const std::vector<Recebimento>& recebimentos); // com a compra ja efetivada
    void Devolver(const wxString& compra); // com ela ja estornada

    // ---- Devolucao de compra (ver ClassDevolucaoCompra)

    struct Atendido
    {
        wxString pedidos;
        Decimal recebida; // ja sem a devolvida
    };
    std::map<wxString, Atendido> Atendidos(const wxString& compra) const; // pelo id do item da compra
    void PrenderDevolucao(const wxString& devolucao);
    void Repor(const wxString& devolucao); // com ela ja efetivada, ou ja desfeita

    // ---- O que falta chegar

    struct Pendente // uma entrega, ou o resto de um item que nao tem programadas
    {
        Item item;
        wxString empresa, fornecedor, sku; // os nomes
        wxString data; // em ISO. Vazia se ninguem sabe
        Decimal falta;
        Decimal em_entrada; // dela, o que esta em uma compra ainda nao efetivada
        bool Atrasada(void) const;
    };
    // Dos pedidos enviados e recebidos em parte. Vazio = todos.
    std::vector<Pendente> Pendentes(const wxString& fornecedor, const wxString& produto) const;
    static wxString SqlAReceber(void); // colunas id_produto, id_local e quantidade

    // ---- No pedido

    std::vector<Item> Itens(const wxString& pedido) const;
    void CompletarPedido(Json& pedido) const; // o recebido e o que falta
    void AtualizarSituacao(const wxString& pedido);
    // Lanca ERPException se a revisao tirou o que ja chegou, ou o que esta em uma entrada.
    void ConferirRevisao(const Json& antes, const Json& gravado) const;
    // As entradas ainda nao efetivadas que tem itens deste pedido, ou so deste item.
    std::vector<wxString> Abertas(const wxString& pedido, const wxString& item = wxString()) const;
    int QuantasEntradas(const wxString& pedido) const;
    DataSet Entradas(const wxString& pedido) const; // a primeira coluna e o codigo da compra
    // Uma entrada nova com o que falta chegar e nao esta em outra. Os valores sao a parte que falta. "compra" e o cadastro dela.
    Json Entrada(const ClassCadastro& compra, const wxString& pedido) const;

private:
    ClassDatabase& database;

    std::vector<Item> Ler(const wxString& onde, const wxString& compra) const; // o reservado, sem o desta
    std::map<wxString, Item> LerLigados(const Json& compra) const;
    wxString SqlUsuario(void) const;
};
