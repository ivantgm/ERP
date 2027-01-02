#pragma once

#include "ClassDatabase.h"
#include "ClassParcelas.h"
#include "Decimal.h"
#include <wx/datetime.h>
#include <functional>
#include <string>
#include <vector>

// Regras da tabela movimento_financeiro, que tem as contas a pagar e a receber, o caixa e os
// bancos. data_pagto vazia e conta em aberto; preenchida, e o dia em que o dinheiro
// entrou ou saiu. Nao ha campo de situacao, e o saldo nunca e gravado. O valor que sai e negativo.
//
// As datas sao texto em ISO, como no banco.
//
// A baixa preenche a data_pagto. Se a conta e paga so em parte, ou em mais de uma forma, cada
// pagamento vira um registro, com id_parcial apontando para ela, e o que falta continua na
// conta, com o valor menor. Assim ha no maximo um registro em aberto para cada conta. Os juros,
// o desconto e a tarifa sao registros dos tipos J, D e F, com id_titulo apontando para o pagamento.
//
// O lancamento avulso (A), a transferencia (T) e o saldo inicial (I) ja nascem com a data_pagto. A
// transferencia sao dois registros: a saida, que tem o id_conta_destino, e a entrada, com
// id_transferencia apontando para a saida. So a saida e editada, e a entrada acompanha.
//
// O adiantamento a um fornecedor usado em uma compra paga a parcela sem dinheiro: as duas partes, a da parcela e a do
// tipo B, que aponta para ela no id_titulo, ficam sem conta corrente (ver ClassAdiantamento).
class ClassFinanceiro
{
public:
    explicit ClassFinanceiro(ClassDatabase& database) : database(database) {}

    // A data ou, se ela cair em um fim de semana ou em um feriado, o proximo dia util.
    wxString ProximoDiaUtil(const wxString& data) const;
    // Vencimento mais antigo que ainda pode ser pago hoje sem atraso: na segunda, o de sabado.
    wxString VencimentoEmDia(void) const;

    // O titulo ja gravado passa a ser a primeira destas parcelas, e as outras sao incluidas, iguais a
    // ele em tudo mais, tambem no rateio. Os valores ja vem com o sinal. Chame dentro da transacao.
    void IncluirParcelas(const wxString& id, const std::vector<ClassParcelas::Parcela>& parcelas);

    // As outras parcelas lancadas junto com este titulo que ainda estao em aberto.
    int OutrasEmAberto(const wxString& id) const;
    void ExcluirOutrasEmAberto(const wxString& id);

    // Lancam CampoException, com este campo:
    // - a conta do plano nao pode ter outras abaixo dela;
    void ConferirPlano(const wxString& id, const std::string& campo) const;
    // - a conta corrente precisa estar ativa e servir a empresa.
    void ConferirConta(const wxString& id, const wxString& empresa, const std::string& campo) const;
    // Lanca ERPException se o titulo ja foi pago ou recebido.
    void ConferirEmAberto(const wxString& id) const;

    // Valor em dinheiro digitado, como "1.234,56". Vazio e zero. Lanca ERPException se for negativo, se
    // tiver mais de 2 casas ou se nao for um numero.
    static Decimal LerValor(const wxString& texto);

    // Todos os valores da baixa sao positivos, a pagar ou a receber.
    struct TituloBaixa
    {
        wxString id;
        Decimal aberto; // como estava na tela, para notar se mudou
        Decimal valor;  // quanto da conta sai do aberto
        Decimal juros;
        Decimal desconto;
        Decimal tarifa; // do banco: aumenta o que se paga e diminui o que se recebe
    };
    struct Pagamento
    {
        wxString forma;
        wxString conta;
        wxString data; // em que o dinheiro entra ou sai da conta corrente
        Decimal valor;
    };
    struct Baixa
    {
        bool pagar = true;
        wxString data; // em que a conta foi paga ou recebida
        wxString documento;
        wxString historico;
        std::vector<TituloBaixa> titulos;
        std::vector<Pagamento> pagamentos;
    };
    static Decimal Total(const TituloBaixa& titulo, bool pagar); // o dinheiro que entra ou sai
    // Confere e grava tudo em uma transacao. "ao_baixar" recebe os registros pagos, ainda dentro dela. Lanca
    // ERPException.
    void Baixar(const Baixa& baixa, const std::function<void(const std::vector<wxString>&)>& ao_baixar = {});
    // O que e estranho e a pessoa precisa confirmar, como pagar antes do vencimento.
    std::vector<wxString> AvisosDaBaixa(const Baixa& baixa) const;
    // Quando o dinheiro de uma forma de pagamento cai na conta: os dias para o credito dela, e
    // depois o proximo dia util.
    wxString DataDoCredito(const wxString& data, int dias) const;

    // Pagamentos da conta deste registro, ou dela inteira, se ele e uma parte. A primeira coluna e o id.
    DataSet Pagamentos(const wxString& id) const;
    // Desfaz a baixa destes pagamentos. O valor volta para o que esta em aberto da mesma conta, se
    // houver, e os juros, o desconto e a tarifa sao excluidos. Lanca ERPException.
    void Estornar(const std::vector<wxString>& ids);
    // Paga esta parte da conta sem dinheiro, e por isso sem conta corrente. O valor e positivo. Devolve o registro pago.
    // Quem chama inclui o lancamento que anula este. Chame dentro da transacao.
    wxString Abater(const wxString& id, const Decimal& valor, const wxString& data, const wxString& historico);
    // Fica um so registro em aberto da conta deste, com a soma dos que estavam. Chame dentro da transacao.
    void JuntarPartes(const wxString& id) { Juntar(Raiz(id)); }
    // A conta do plano marcada para os juros, os descontos ou as tarifas, se nao tiver outras abaixo. Vazia se nao houver.
    wxString PlanoDoAjuste(const char* uso) const;
    // O registro ou, se um estorno o juntou a outro, esse outro.
    wxString Vigente(const wxString& id) const;

    // ---- Caixa e bancos

    struct SaldoInicial
    {
        wxString data; // vazia se a conta nao tem
        Decimal valor; // do comeco do dia; pode ser negativo
    };
    SaldoInicial LerSaldoInicial(const wxString& conta) const;
    // Sem a data, tira o que houver. Chame dentro da transacao. Lanca CampoException, com o campo
    // "/saldo_inicial_data", se ja houver lancamentos antes da data, e ERPException se nao houver uma empresa.
    void GravarSaldoInicial(const wxString& conta, const SaldoInicial& saldo);
    // Ultimo dia do periodo fechado da conta (ver ClassConciliacao). Vazio se nada esta fechado.
    wxString FechadaAte(const wxString& conta) const;
    // Lanca CampoException se a data for antes do saldo inicial da conta, que ja inclui o que veio antes, ou
    // de um periodo fechado.
    void ConferirPeriodo(const wxString& conta, const wxString& data, const std::string& campo) const;
    // Lanca ERPException se o lancamento, a outra ponta dele, ou os juros, o desconto e a tarifa estao
    // conciliados com o banco ou em um periodo fechado.
    void ConferirLivre(const wxString& id) const;
    // Completa um lancamento avulso ou uma transferencia que acabou de ser gravado: as outras datas sao a
    // do pagamento, e a entrada da transferencia fica igual a saida. Chame dentro da transacao, tambem ao excluir.
    void AcertarLancamento(const wxString& id);

    struct Resumo // de uma conta, em um periodo
    {
        Decimal anterior; // com o saldo inicial, mesmo que seja do periodo
        Decimal entradas;
        Decimal saidas; // positivas
        Decimal Final(void) const { return anterior + entradas - saidas; }
    };
    Resumo Resumir(const wxString& conta, const wxString& de, const wxString& ate) const; // data vazia: sem limite
    // O que entra no saldo desta conta: "FROM ... WHERE ...", com este apelido na tabela. Fica de fora o que
    // esta em uma carteira que nao compoe o caixa.
    static wxString SqlDoSaldo(const wxString& apelido, const wxString& conta);
    // O tipo por extenso, como "Pagamento".
    wxString SqlTipo(const wxString& apelido) const;
    // Posicao no extrato, para ordenar: o saldo inicial e o primeiro do dia.
    static wxString SqlPosicao(const wxString& apelido) { return "CASE WHEN " + apelido + ".tipo = 'I' THEN 0 ELSE " + apelido + ".id END"; }

private:
    ClassDatabase& database;

    // Parte de um titulo que e paga por um dos pagamentos.
    struct Parte
    {
        size_t pagamento;
        Decimal dinheiro;
        Decimal valor, juros, desconto, tarifa;
    };
    // Usa o que resta de cada pagamento, na ordem deles.
    static std::vector<Parte> Repartir(const TituloBaixa& titulo, bool pagar, std::vector<Decimal>& resta);
    void ConferirBaixa(const Baixa& baixa) const;
    void IncluirAjuste(const wxString& pagamento, const char* tipo, const Decimal& valor);
    wxString Separar(const wxString& id); // inclui uma parte desta conta, ainda com o valor zero, e devolve o id
    wxString Raiz(const wxString& id) const; // a conta de que este registro e uma parte, ou ele mesmo
    void Juntar(const wxString& raiz);

    bool DiaUtil(const wxDateTime& dia) const;
    wxString SqlUsuario(void) const;
    wxString SqlOutrasEmAberto(const wxString& id) const; // a condicao
};
