#pragma once

#include "ClassFinanceiro.h"
#include "ClassOFX.h"
#include <map>

// Conciliacao das contas correntes: diz quais lancamentos da movimento_financeiro ja apareceram no extrato
// do banco. A data_conciliacao e o dia em que apareceram, e o id_extrato_bancario, a linha do extrato, se
// ela veio de um arquivo. Uma linha pode ser de varios lancamentos, com a mesma soma.
//
// As linhas do arquivo OFX ficam na extrato_bancario, e o saldo que o banco informou, na extrato_saldo. As
// regras da extrato_classificacao dizem, por um pedaco do historico, como lancar uma linha, ou se ela e
// ignorada.
//
// conta_corrente.fechada_ate trava tudo o que tem a data_pagto ate esse dia: ver ClassFinanceiro.
class ClassConciliacao
{
public:
    explicit ClassConciliacao(ClassDatabase& database) : database(database), financeiro(database) {}

    // ---- Arquivo do banco

    // O que parece errado, se o arquivo nao for desta conta. Vazio se estiver tudo certo.
    wxString AvisoDaConta(const wxString& conta, const ExtratoOFX& extrato) const;
    struct Importacao
    {
        int novas = 0;
        int repetidas = 0; // ja tinham sido importadas
        int fora = 0;      // de antes do saldo inicial, ou de um periodo fechado
        int ignoradas = 0; // das novas, por uma regra
    };
    Importacao Importar(const wxString& conta, const ExtratoOFX& extrato);

    // ---- O que a tela mostra

    struct Linha // do extrato
    {
        wxString id;
        wxString conta;
        wxString data;
        Decimal valor;
        wxString historico;
        wxString documento;
        wxString regra; // o plano de contas dela; vazio se nenhuma serve
        wxString plano, centro, forma; // o id de cada um, pela regra
    };
    struct Movimento // um lancamento, ou um pagamento com os juros, o desconto e a tarifa dele
    {
        std::vector<wxString> ids;
        wxString data;
        wxString conciliacao;
        wxString linha; // do extrato
        wxString tipo;  // por extenso
        wxString id_pessoa;
        wxString quem; // a pessoa ou, na transferencia, a outra conta
        wxString historico;
        wxString documento;
        Decimal valor;
    };
    enum class Situacao { AConciliar, Conciliados, Ignoradas };
    static const int MAXIMO = 2000; // linhas de cada lista
    // Data vazia e sem limite.
    std::vector<Linha> Linhas(const wxString& conta, Situacao situacao, const wxString& de, const wxString& ate) const;
    // Pela data_pagto ou, dos conciliados, pela data_conciliacao. Sem o saldo inicial.
    std::vector<Movimento> Movimentos(const wxString& conta, bool conciliados, const wxString& de, const wxString& ate, bool somar) const;
    // Os movimentos que parecem ser de cada linha: o mesmo valor, em uma data proxima. Cada um serve a uma so.
    static std::map<size_t, std::vector<size_t>> Sugerir(const std::vector<Linha>& linhas, const std::vector<Movimento>& movimentos);

    // Soma do que ja apareceu no banco ate este dia: tem de ser igual ao saldo dele.
    Decimal SaldoConciliado(const wxString& conta, const wxString& ate) const;
    // O ultimo que o banco informou ate este dia. Vazia a data, se nenhum.
    ClassFinanceiro::SaldoInicial SaldoDoBanco(const wxString& conta, const wxString& ate) const;

    // ---- Conciliar. Todas lancam ERPException.

    // Quantos destes tem a data_pagto depois da data da linha.
    int PagosDepois(const Linha& linha, const std::vector<wxString>& ids) const;
    // A soma dos lancamentos tem de ser igual ao valor da linha. A data_pagto dos que estao depois dela
    // passa a ser a do banco, se "acertar", ou da erro.
    void Conciliar(const wxString& linha, const std::vector<wxString>& ids, bool acertar = false);
    // O mesmo, para quem ja esta em uma transacao.
    void Ligar(const wxString& linha, const std::vector<wxString>& ids, bool acertar = false);
    // Com os juros, o desconto e a tarifa destes pagamentos.
    std::vector<wxString> ComAjustes(const std::vector<wxString>& pagamentos) const;
    // Sem o arquivo: nesta data ou, vazia, na do pagamento de cada um.
    void ConciliarSemExtrato(const std::vector<wxString>& ids, const wxString& data);
    // Os que foram conciliados juntos com a mesma linha voltam juntos.
    void Desfazer(const std::vector<wxString>& ids);

    void Ignorar(const std::vector<wxString>& linhas, bool ignorar);
    void ExcluirLinhas(const std::vector<wxString>& linhas); // se o arquivo for importado de novo, elas voltam
    // Inclui e concilia um lancamento avulso para cada uma das linhas que tem regra. Devolve quantos.
    int LancarPelasRegras(const std::vector<wxString>& linhas);
    // A empresa da conta, se so uma pode usar. Vazia se forem varias.
    wxString EmpresaDaConta(const wxString& conta) const;

    // ---- Periodo fechado

    // O saldo do banco nesse dia tem de ser igual ao conciliado, sem linhas do extrato por conciliar.
    void Fechar(const wxString& conta, const wxString& data, const Decimal& saldo);
    void Reabrir(const wxString& conta, const wxString& data); // continua fechada ate este dia, ou nada, se vazia
    // Os que entram no saldo ate este dia e ainda nao apareceram no banco.
    int Pendentes(const wxString& conta, const wxString& ate) const;

private:
    ClassDatabase& database;
    ClassFinanceiro financeiro;

    struct Regra
    {
        wxString texto; // sem acentos
        bool ignorar;
        wxString plano, centro, forma;
        wxString nome;
    };
    std::vector<Regra> Regras(void) const; // as de texto maior antes
    static const Regra* Procurar(const std::vector<Regra>& regras, const wxString& historico);
    Linha LerLinha(const wxString& id) const; // lanca ERPException se nao puder ser conciliada
    void ConferirAberto(const wxString& conta, const wxString& data) const;
    void AcertarData(const wxString& id, const wxString& data);
    void GravarSaldo(const wxString& conta, const wxString& data, const Decimal& saldo);
    wxString Lista(const std::vector<wxString>& ids) const; // para o IN. Lanca ERPException se vazia
    wxString SqlEditado(void) const;
    wxString SqlUsuario(void) const;
};
