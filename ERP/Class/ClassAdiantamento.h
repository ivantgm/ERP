#pragma once

#include "ClassPedidoCompra.h"
#include <vector>

// Adiantamento ao fornecedor: o sinal pago em um pedido de compra, antes de a mercadoria chegar. Tudo fica em
// movimento_financeiro, com o id_pedido_compra, no plano de contas marcado para isso, que nao entra no resultado:
// - P, o adiantamento, uma conta a pagar como as outras;
// - B, o que foi usado em uma compra, com o sinal trocado e sem conta corrente. Aponta, no id_titulo, para a parte da parcela
//   que ele pagou, tambem sem conta corrente e no plano de contas da compra: os dois se anulam;
// - R, o que nao foi usado e o fornecedor vai devolver.
//
// O saldo nunca e gravado: e a soma deles.
class ClassAdiantamento
{
public:
    using Json = ClassPedidoCompra::Json;

    explicit ClassAdiantamento(ClassDatabase& database) : database(database) {}

    struct Saldo // de um pedido. Todos positivos
    {
        Decimal aberto; // ainda nao pago
        Decimal pago;
        Decimal usado;
        Decimal devolver; // o fornecedor vai devolver, ou ja devolveu
        Decimal Lancado(void) const { return aberto + pago - devolver; }
        Decimal Disponivel(void) const { return pago - usado - devolver; }
    };
    Saldo Ler(const wxString& pedido) const;
    static Decimal Total(const Json& pedido); // o maximo: o pedido sem o que foi cancelado
    DataSet Listar(const wxString& pedido) const; // id, o que, vencimento, baixa, valor e situacao
    bool Pode(void) const; // o usuario tem a permissao

    // ---- No pedido. Conferem de novo, e gravam, em uma transacao. Devolvem o id da conta

    void ConferirLancar(const Json& pedido) const; // lanca ERPException se a situacao ou o plano de contas nao deixar
    wxString Lancar(const wxString& pedido, const Decimal& valor, const wxString& vencimento);
    wxString Cobrar(const wxString& pedido, const Decimal& valor, const wxString& vencimento); // o que nao vai ser usado
    void Excluir(const wxString& conta); // so em aberto

    // ---- Na transacao que mudou o pedido (ver ClassControlePedido)

    void ConferirTotal(const wxString& pedido) const; // lanca ERPException se os adiantamentos passam dele
    // Nada mais vai chegar: exclui o que esta em aberto, e cobra o que foi pago e nao usado. Diz o que fez; vazio se nada.
    wxString Encerrar(const wxString& pedido);
    wxString Retomar(const wxString& pedido); // desfaz a cobranca que ainda nao foi recebida

    // ---- Na compra (ver ClassEfetivacaoCompra)

    struct DoPedido
    {
        wxString pedido;
        Decimal disponivel;
        Decimal aberto;
        bool operator==(const DoPedido& outro) const { return pedido == outro.pedido && disponivel == outro.disponivel && aberto == outro.aberto; }
    };
    std::vector<DoPedido> DosItens(const std::vector<wxString>& itens) const; // pelos ids dos itens do pedido. So os que tem algum
    static Decimal Disponivel(const std::vector<DoPedido>& pedidos);
    // Quanto usar em cada parcela, da que vence antes para a que vence depois.
    static std::vector<Decimal> Sugerir(const std::vector<ClassParcelas::Parcela>& parcelas, const Decimal& disponivel);
    // "contas" sao as das parcelas, ja gravadas. Chame dentro da transacao.
    void Usar(const wxString& compra, const wxString& data, const std::vector<wxString>& contas, const std::vector<Decimal>& usos, const std::vector<DoPedido>& pedidos);

    // ---- Estornar um pagamento (ver ClassFinanceiro)

    void PrenderPedidos(const std::vector<wxString>& contas); // antes de ler
    // Lanca ERPException se este pagamento foi feito com um adiantamento, ou se e de um que ja foi usado.
    void ConferirEstorno(const wxString& pagamento) const;

private:
    ClassDatabase& database;

    void Prender(const wxString& pedido);
    wxString Plano(const wxString& pedido) const; // o dos que ja foram lancados ou, sem nenhum, o marcado
    wxString Incluir(const wxString& pedido, const char* tipo, const Decimal& valor, const wxString& vencimento, const wxString& historico);
    wxString SqlUsuario(void) const;
};
