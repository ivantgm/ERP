#pragma once

#include "ClassDatabase.h"
#include "Decimal.h"
#include <vector>

// Consultas do financeiro: o fluxo de caixa previsto, a posicao de cada pessoa e o resultado pelo plano de contas.
// Nada e gravado. As transferencias e os saldos iniciais so contam no saldo, porque nao sao receita nem despesa.
//
// As datas sao texto em ISO, e vazia e sem limite. Empresa vazia e todas. O que sai e negativo, menos na posicao.
//
// Cada numero mostrado tem uma lista de lancamentos: um SELECT com as colunas "id" e "valor", que e a parte do
// lancamento que entrou nele. Quem mostra a lista e a FrameLancamentos.
class ClassConsultaFinanceira
{
public:
    explicit ClassConsultaFinanceira(ClassDatabase& database) : database(database) {}

    // ---- Fluxo de caixa previsto: as contas em aberto, na data_prevista, e o que ja foi pago ou recebido mas so
    // entra na conta corrente depois de hoje. Fica de fora a carteira que nao compoe o caixa.

    enum class Agrupar { Dia, Semana, Mes };
    struct Previsto // de um dia, de uma semana ou de um mes. So os que tem algum valor
    {
        wxString de;
        wxString ate;
        bool vencidas = false; // as de antes de hoje, que contam no saldo de hoje
        Decimal entradas;
        Decimal saidas;
        Decimal pedidos; // de compra, tambem negativo
        Decimal saldo; // no fim
    };
    struct Fluxo
    {
        Decimal hoje; // saldo de todas as contas correntes
        std::vector<Previsto> periodos;
        wxString negativo; // primeiro dia em que o saldo fica negativo
        Decimal entradas, saidas, pedidos, final;
        Decimal sem_data; // dos pedidos, o que nao tem previsao de entrega, e fica de fora. Positivo
    };
    struct DoPedido // uma parcela prevista de um pedido de compra
    {
        wxString pedido, fornecedor; // o numero e o nome
        wxString data; // em ISO. Vazia se ninguem sabe a entrega
        Decimal valor; // positivo
    };
    // Com "pedidos", as parcelas deles que vem de PedidosPrevistos() contam como saidas.
    Fluxo Prever(const wxString& empresa, const wxString& ate, Agrupar agrupar, bool vencidas, const std::vector<DoPedido>& pedidos = {}) const;
    // O que falta receber dos pedidos de compra enviados, pela previsao de entrega e pela condicao de pagamento. A entrega
    // atrasada conta a partir de hoje. O adiantamento, pago ou nao, sai antes das que vencem primeiro: o que esta em aberto ja
    // e uma conta a pagar. Em ordem de data.
    std::vector<DoPedido> PedidosPrevistos(const wxString& empresa) const;
    wxString SqlDoPrevisto(const wxString& empresa, const Previsto& previsto) const;

    // ---- Posicao por pessoa. Todos os valores sao positivos.

    // Uma linha por pessoa: id, nome, receber_vencido, receber, pagar_vencido, pagar, aberto, recebido e pago. Os tres
    // de "vencer" sao os que ainda nao venceram, "aberto" e a diferenca entre o que ha a receber e a pagar, e os dois
    // ultimos sao os do periodo.
    enum class Mostrar { EmAberto, Vencidas, Todas };
    wxString SqlDaPosicao(const wxString& empresa, const wxString& de, const wxString& ate, Mostrar mostrar) const;
    // O que esta em aberto e o que foi pago ou recebido no periodo.
    wxString SqlDaPessoa(const wxString& pessoa, const wxString& empresa, const wxString& de, const wxString& ate) const;

    // ---- Resultado por plano de contas, com o rateio

    struct Filtro
    {
        wxString empresa;
        wxString centro;
        wxString de, ate;
        bool emissao = false;  // pela data da emissao, tambem o que esta em aberto; senao, pela do pagamento
        bool resultado = true; // so as contas do plano que entram no resultado
    };
    struct Conta
    {
        wxString codigo;
        wxString nome;
        int nivel = 1; // o primeiro e 1
        Decimal valor; // com o das contas abaixo dela
        bool tem_percentual = false;
        Decimal percentual; // das receitas
        std::vector<wxString> planos; // ela e as de baixo; vazio nas duas sem plano de contas
    };
    struct Resultado
    {
        std::vector<Conta> contas; // so as que tem algum lancamento, na ordem da arvore
        Decimal receitas; // soma das contas do primeiro nivel com valor positivo
        Decimal despesas; // idem, negativo
    };
    Resultado Calcular(const Filtro& filtro) const;
    wxString SqlDaConta(const Filtro& filtro, const Conta& conta) const;

    // ---- Para as telas

    // Condicao, com o WHERE, de que cada palavra esta em alguma destas colunas ou, se for um numero, e o "valor". As
    // colunas que comecam com "data" sao procuradas como datas. Vazia se nao houver palavras.
    static wxString SqlProcurar(ClassDatabase& database, const wxString& texto, const std::vector<wxString>& colunas);

private:
    ClassDatabase& database;

    wxString DaEmpresa(const wxString& empresa) const; // condicao
    wxString NoPeriodo(const wxString& coluna, const wxString& de, const wxString& ate) const; // idem
    wxString SqlPrevistos(const wxString& empresa) const;
    wxString SqlRateados(const Filtro& filtro) const;
};
