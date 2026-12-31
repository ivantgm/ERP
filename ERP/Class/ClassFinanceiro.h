#pragma once

#include "ClassDatabase.h"
#include "Decimal.h"
#include <wx/datetime.h>
#include <string>
#include <vector>

// Regras da tabela movimento_financeiro, que tem as contas a pagar e a receber e vai ter tambem o
// caixa e os bancos. data_pagto vazia e conta em aberto; preenchida, e o dia em que o dinheiro
// entrou ou saiu. Nao ha campo de situacao, e o saldo nunca e gravado. O valor que sai e negativo.
//
// As datas sao texto em ISO, como no banco.
//
// A baixa preenche a data_pagto. Se a conta e paga so em parte, ou em mais de uma forma, cada
// pagamento vira um registro, com id_parcial apontando para ela, e o que falta continua na
// conta, com o valor menor. Assim ha no maximo um registro em aberto para cada conta. Os juros,
// o desconto e a tarifa sao registros dos tipos J, D e F, com id_titulo apontando para o pagamento.
class ClassFinanceiro
{
public:
    explicit ClassFinanceiro(ClassDatabase& database) : database(database) {}

    // A data ou, se ela cair em um fim de semana ou em um feriado, o proximo dia util.
    wxString ProximoDiaUtil(const wxString& data) const;
    // Vencimento mais antigo que ainda pode ser pago hoje sem atraso: na segunda, o de sabado.
    wxString VencimentoEmDia(void) const;

    struct Parcela
    {
        wxString vencimento;
        Decimal valor;
    };
    static const int MAXIMO_PARCELAS = 360;
    // Divide o valor em parcelas de centavos inteiros: a diferenca fica na ultima. O vencimento da
    // primeira e o informado, e o das outras, de tantos em tantos dias ou, com 0, no mesmo dia dos
    // meses seguintes. Lanca ERPException se nao der ao menos um centavo para cada.
    static std::vector<Parcela> Dividir(const Decimal& valor, const wxString& vencimento, int quantidade, int dias);
    // O titulo ja gravado passa a ser a primeira destas parcelas, e as outras sao incluidas, iguais a
    // ele em tudo mais, tambem no rateio. Os valores ja vem com o sinal. Chame dentro da transacao.
    void IncluirParcelas(const wxString& id, const std::vector<Parcela>& parcelas);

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
    // Confere e grava tudo em uma transacao. Lanca ERPException.
    void Baixar(const Baixa& baixa);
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
    // O registro ou, se um estorno o juntou a outro, esse outro.
    wxString Vigente(const wxString& id) const;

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
    wxString PlanoDoAjuste(const char* uso) const;
    wxString Raiz(const wxString& id) const; // a conta de que este registro e uma parte, ou ele mesmo
    void Juntar(const wxString& raiz);

    bool DiaUtil(const wxDateTime& dia) const;
    wxString SqlUsuario(void) const;
    wxString SqlOutrasEmAberto(const wxString& id) const; // a condicao
};
