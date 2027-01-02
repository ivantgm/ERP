#pragma once

#include "ClassAdiantamento.h"
#include "ClassRecebimentoPedido.h"
#include <map>
#include <string>
#include <vector>

// Efetivar uma entrada de compra (ver ClassCompra) alimenta o estoque, o contas a pagar e os precos dos produtos, e
// baixa os pedidos de compra ligados (ver ClassRecebimentoPedido), tudo em uma transacao. Estornar desfaz, e a compra volta a ficar em digitacao ou, se teve conferencia, conferida.
//
// O que foi gravado aponta para a compra: produto_estoque.id_compra_item, movimento_financeiro.id_compra e
// produto_preco_historico.id_compra. Nas telas deles, nada disso pode ser excluido.
class ClassEfetivacaoCompra
{
public:
    using Json = ClassCompra::Json;

    explicit ClassEfetivacaoCompra(ClassDatabase& database) : database(database) {}

    struct Preco // de um produto, antes e depois. Texto como no banco, e vazio se nao houver
    {
        wxString produto, sku, nome;
        wxString custo_antes, markup_antes, venda_antes;
        wxString custo, markup, venda;
        bool operator==(const Preco& outro) const;
    };
    struct Conflito // o lote ja existe no produto, com outra validade
    {
        std::string chave; // para as Escolhas
        wxString produto, lote;
        wxString no_cadastro, na_compra; // as validades, em ISO
    };
    using Escolhas = std::map<std::string, bool>; // true se vale a validade da compra

    struct Previa // o que vai acontecer, para a pessoa conferir
    {
        Json compra;
        Json entrada; // a mesma, com a quantidade no estoque e os lotes que entram: os da nota ou os da conferencia
        Escolhas escolhas;
        std::vector<Conflito> conflitos; // os que ainda nao tem escolha
        std::vector<Preco> precos;
        std::vector<wxString> avisos;
        std::vector<wxString> diferencas; // entre a nota e os pedidos, acima da tolerancia da empresa
        bool exige_permissao = false; // por causa das diferencas
        std::vector<ClassRecebimentoPedido::Recebimento> recebimentos;
        std::vector<wxString> pedidos; // como fica cada item dos pedidos ligados
        size_t movimentos = 0; // de estoque
        std::vector<ClassParcelas::Parcela> parcelas; // as contas a pagar
        std::vector<ClassAdiantamento::DoPedido> adiantamentos; // dos pedidos ligados. Vazio se a compra nao gera contas
        std::vector<Decimal> usos; // quanto do adiantamento paga cada parcela. Preparar() sugere, e a pessoa pode mudar
    };
    // Lanca ERPException, com tudo o que falta, se ela ainda nao puder ser efetivada.
    Previa Preparar(const wxString& id, const Escolhas& escolhas = {}) const;
    // Lanca ERPException se algo mudou depois da previa, se ela ainda tem conflitos, ou se o usuario nao pode aceitar as diferencas.
    void Efetivar(const Previa& previa);
    bool PodeAceitar(const Previa& previa) const; // o usuario pode efetivar com as diferencas dela

    // Devolve o que nao voltou, como o preco de um produto que mudou depois. Lanca ERPException se uma parcela foi paga
    // ou remanejada, se a compra tem uma devolucao efetivada, ou se o estoque ficaria negativo.
    std::vector<wxString> Estornar(const wxString& id);
    wxString Quem(const wxString& id) const; // quem efetivou e quando, para a mensagem

    // Lancam ERPException se o registro veio de uma compra. "acao" completa a mensagem, como "excluir".
    static void RecusarMovimento(ClassDatabase& database, const wxString& id, const wxString& acao);
    static void RecusarConta(ClassDatabase& database, const wxString& id, const wxString& acao);

private:
    struct Lote // de um item da compra, como vai ficar no cadastro
    {
        wxString id; // vazio se ainda nao existe
        wxString fabricacao, validade;
        bool mudou = false; // ou estava excluido
    };
    ClassDatabase& database;

    void Prender(const wxString& id); // a compra, os produtos e os pedidos dela, ate o fim da transacao
    wxString SqlUsuario(void) const;
    wxString SqlTexto(const wxString& texto) const; // vazio e NULL
    wxString Descricao(const Json& compra) const; // para os historicos

    // Junta em "previa" o conflito e o aviso de vencido, se houver.
    Lote Resolver(const wxString& produto, const Json& lote, const wxString& nome, Previa& previa) const;
    wxString GravarLote(const wxString& produto, const Json& lote, const Lote& resolvido);
    void PrepararPrecos(Previa& previa) const;
    void PrepararContas(Previa& previa) const;
    void GravarEstoque(const Previa& agora);
    void GravarContas(const Previa& previa);
    void GravarPrecos(const Previa& previa, const wxString& id);

    void ConferirContas(const wxString& id) const; // se nada foi pago com dinheiro
    void VoltarEstoque(const wxString& id);
    std::vector<wxString> VoltarPrecos(const wxString& id);
};
