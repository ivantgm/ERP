#pragma once

#include "ClassCadastro.h"
#include "ClassImposto.h"
#include <string>
#include <vector>

// Nota fiscal (NF-e e NFC-e), do layout "nota_fiscal": as contas e as conferencias que nao dependem
// da tela. Quem calcula os impostos e a ClassImposto, e quem emite, a ClassEmissorNFe.
//
// Cada imposto do item fica inteiro em um blob (icms, ipi, pis, cofins e reforma), com os nomes dos
// campos da NF-e. O CST e os valores principais tem tambem uma coluna, para consultas, que e so uma
// copia, feita por Calcular().
class ClassNotaFiscal
{
public:
    using Json = ClassCadastro::Json;

    explicit ClassNotaFiscal(ClassDatabase& database) : database(database), impostos(database) {}

    // "S" se a empresa usa CSOSN (Simples e MEI) ou "N" se usa CST. Lanca CampoException se ela, pelo
    // codigo, estiver sem o regime tributario.
    std::string Regime(const wxString& empresa) const;

    // O que o cadastro do produto traz para um item, e o da pessoa para a nota: o caminho do campo,
    // no item ou na nota, e o valor. Em um lookup, o valor e o id.
    using Valores = std::vector<std::pair<Json::json_pointer, Json>>;
    Valores DoProduto(const wxString& produto) const;
    Valores DaPessoa(const wxString& pessoa) const;

    // Os outros enderecos da pessoa, sem o que DaPessoa() usa, para o local de entrega ou de retirada: como
    // mostrar cada um e o que ele preenche. "local" e o objeto dele na nota, "entrega" ou "retirada".
    std::vector<std::pair<wxString, Valores>> OutrosEnderecos(const wxString& pessoa, const std::string& local) const;
    static Valores SemLocal(const std::string& local); // para limpar

    // O cadastro da empresa diz que o preco de venda ja tem o IBS e a CBS.
    bool PrecoComImpostos(const wxString& empresa) const;

    // Quantidade vezes o valor unitario, com 2 casas; null se faltar um dos dois. Na nota complementar com a
    // quantidade zerada, vale o total que a pessoa digitou.
    static Json TotalDoItem(const Json& quantidade, const Json& valor_unitario);

    // O total do item menos o desconto, mais frete, seguro e outras despesas, sem os impostos; null sem total.
    static Json LiquidoDoItem(const Json& item);

    // Acerta o total de cada item, divide entre eles o desconto, o frete, o seguro e as outras despesas da
    // nota, calcula os impostos, copia os valores deles para as colunas e soma tudo em "totais". Um valor
    // fora do limite lanca ERPException.
    void Calcular(Json& nota);
    // So os totais e os impostos deste item, com o cabecalho da nota, enquanto ele e digitado.
    void CalcularItem(const Json& nota, Json& item);
    // O que faltou para os impostos no ultimo calculo.
    const std::vector<wxString>& Avisos(void) const { return impostos.Avisos(); }
    // Le de novo os cadastros que o calculo usa.
    void Esquecer(void) { impostos.Esquecer(); }

    // O que impede ate um rascunho de ser gravado. Lanca CampoException.
    void Conferir(const Json& nota) const;

    // Lanca ERPException se a nota, como esta no banco, nao for um rascunho nem uma rejeitada. "acao"
    // completa a mensagem, como "alterada".
    void ConferirSituacao(const wxString& id, const wxString& acao) const;
    // E, para excluir, tambem a que o cliente ja recebeu em contingencia.
    void ConferirExclusao(const wxString& id) const;

    // Ao excluir uma nota que ja pegou um numero, sem ser autorizada, ele volta para a empresa, se for o ultimo dela.
    // Senao, fica sem uso, e aparece na ClassInutilizacao.
    wxString NumeroSemUso(const wxString& id) const; // vazio se nenhum vai ficar
    void DevolverNumero(const wxString& id) const; // na transacao da exclusao
    // Se ela estava no lugar de outra, sem resposta, a outra volta a ser a nota da venda. Tambem na transacao da exclusao.
    void SoltarAnterior(const wxString& id) const;

    // Se tem os 44 caracteres e o digito verificador confere.
    static bool ChaveValida(const wxString& chave);
    // O digito verificador dos 43 primeiros caracteres; 0 se algum deles nao puder estar em uma chave.
    static wxUniChar DigitoDaChave(const wxString& chave);

private:
    ClassDatabase& database;
    ClassImposto impostos;

    // O valor unitario e o total, antes dos impostos. Precisa de impostos.SetNota().
    void PorPreco(Json& item) const;
    void ConferirDevolucao(const Json& nota) const; // finalidade 4
    void ConferirItem(const Json& item, const wxString& nome, const std::string& regime, bool complementar) const;
};
