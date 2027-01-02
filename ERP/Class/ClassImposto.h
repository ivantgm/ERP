#pragma once

#include "ClassDatabase.h"
#include "Decimal.h"
#include <map>
#include <set>
#include <string>
#include <vector>

// Calculo dos impostos de um item da nota (layout "nota_fiscal"): escolhe a regra da familia tributaria do
// produto, conforme a operacao, e preenche o CFOP e os objetos icms, ipi, pis, cofins e reforma.
//
// O que a pessoa muda a mao fica em "alterados", no item: os caminhos dos campos, como "icms.pICMS", com
// espaco entre eles. O calculo nunca troca esses campos, e usa o valor deles nas outras contas. Todos os
// outros sao refeitos, ou esvaziados se o CST nao os usa.
//
// O IBS, a CBS e o Seletivo sao cobrados por fora do preco so quando a aliquota do periodo diz isso
// ("cobrado", em aliquota_ibs_cbs). Ate la, o IBS e a CBS so aparecem na nota, e o PIS e a Cofins valem.
//
// A empresa pode ter o IBS e a CBS dentro do preco de venda (preco_com_ibs_cbs). O preco fica entao em
// "preco_final", no item, e o calculo os tira dali e acha o valor unitario da nota, que e sem eles.
//
// A nota complementar de uma que esta no ERP (ver ClassComplemento) usa a operacao e a data da original. O CST, as
// aliquotas e o que mais nao for um valor ficam no item como vieram dela, e so os valores sao refeitos.
class ClassImposto
{
public:
    using Json = nlohmann::ordered_json;

    explicit ClassImposto(ClassDatabase& database) : database(database) {}

    // Le da nota o que decide os impostos: empresa, natureza, destinatario, entrega, data e modelo. O que
    // faltar nela conta como vazio.
    void SetNota(const Json& nota);
    // O que vem dos cadastros e lido uma vez so, porque a tela calcula a cada letra. Chame ao abrir uma
    // nota e ao gravar, para ler de novo.
    void Esquecer(void);

    // Sem a empresa, ou o regime dela, nao muda nada. Muda o valor unitario e o total so de quem tem o
    // "preco_final", e espera neles esse preco.
    void Calcular(Json& item);

    // O IBS, a CBS e o Seletivo desta nota entram no que o cliente paga.
    bool Cobra(void) const { return cobra; }
    // O preco de venda desta empresa ja tem o IBS e a CBS.
    bool PrecoComImpostos(void) const { return preco_com_ibs_cbs; }
    // O que faltou para calcular, desde SetNota(), sem repetir.
    const std::vector<wxString>& Avisos(void) const { return avisos; }

    // Os campos que a pessoa mudou, dos que o calculo preenche. EhImposto() diz se "/icms/pICMS" e um deles.
    using Alterados = std::set<std::string>;
    static bool EhImposto(const Json::json_pointer& campo);
    static std::string NomeDoCampo(const Json::json_pointer& campo); // "icms.pICMS"
    static Alterados LerAlterados(const Json& item);
    static void PorAlterados(Json& item, const Alterados& alterados);
    // Tira do item os impostos que a pessoa nao mudou, para virem todos da regra: ele e de outro produto, ou mudou o CST.
    static void Esvaziar(Json& item);

    bool Complementar(void) const { return complementar; } // a nota de SetNota()
    // Veio de uma devolucao de compra (ver ClassNotaDevolucao): os valores e os impostos sao os da nota do fornecedor, e Calcular()
    // nao muda nenhum.
    bool Devolucao(void) const { return devolucao; }

    // Um valor ou uma quantidade da operacao, e nao uma aliquota ou um codigo, pelo nome do campo na NF-e.
    static bool EhValor(const std::string& campo);

private:
    using Linha = std::map<std::string, wxString>; // de uma consulta, pelo nome da coluna
    struct Grupo; // um dos objetos do item
    struct Conta; // o item, durante o calculo

    // Quem paga o IBS e a CBS por qual regime.
    enum class Reforma { Nenhuma, Regular, Simples, SimplesSemIBS };

    ClassDatabase& database;
    std::map<wxString, Linha> lidos;
    std::vector<wxString> avisos;

    // Da nota:
    bool pronta = false;
    wxString empresa, emissao, natureza, nome_natureza, regime, uf_origem, uf_destino, municipio, destinatario;
    bool nfce = false;
    bool interestadual = false;
    bool consumidor_final = false;
    bool difal = false; // venda para nao contribuinte de outro estado
    bool compra_devolvida = false;
    bool complementar = false;
    bool devolucao = false;
    bool da_original = false; // que esta no ERP
    bool sem_ibs_cbs_no_icms = false;
    bool preco_com_ibs_cbs = false;
    bool cobra = false;
    Reforma reforma = Reforma::Nenhuma;

    void Avisar(const wxString& aviso);
    Linha Ler(const wxString& sql); // a primeira; vazia se nao houver
    wxString NoPeriodo(void) const; // condicao de vigencia
    Linha LerRegra(const Linha& produto, bool avisar);
    Linha LerOriginal(const Json& nota); // a que esta nota complementa; vazia se nao estiver no ERP
    Linha AliquotaDoEstado(const wxString& uf);
    Linha AliquotaIBSCBS(void);
    Linha DoSimples(const wxString& atividade);
    Decimal Interestadual(const wxString& origem) const;

    void CalcularPorFora(Conta& conta);
    void CalcularPorDentro(Conta& conta);
    void CalcularTodos(Conta& conta);
    void CalcularIPI(Conta& conta);
    void CalcularICMS(Conta& conta);
    void CalcularST(Conta& conta, Grupo& icms, const Decimal& proprio);
    void CalcularDifal(Conta& conta, Grupo& icms, const wxString& cst);
    void CalcularPisCofins(Conta& conta, const std::string& nome);
    void CalcularSeletivo(Conta& conta);
    void CalcularIBSCBS(Conta& conta);
};
