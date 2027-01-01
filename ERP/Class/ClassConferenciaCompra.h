#pragma once

#include "ClassCompra.h"
#include <vector>

// Conferencia da mercadoria de uma entrada de compra (ver ClassCompra), que e opcional: a compra e liberada, alguem conta
// o que chegou, e a contagem e comparada com a nota. Quem conta nao ve a quantidade da nota antes de concluir.
//
// Cada leitura e uma linha em compra_conferencia, com a quantidade na unidade do produto. A comparacao e por produto, somando
// os itens, e por lote nos que o controlam. O que foi decidido sobre cada diferenca fica em compra_diferenca, e a nota,
// em compra_item, nao muda.
class ClassConferenciaCompra
{
public:
    using Json = ClassCompra::Json;

    explicit ClassConferenciaCompra(ClassDatabase& database) : database(database) {}

    // ---- Situacao da compra

    // De em digitacao para em conferencia. Sem aproveitar, o que ja tinha sido contado e descartado. Lanca ERPException se
    // faltar o produto ou a quantidade de um item, ou se nenhum controlar estoque.
    void Liberar(const wxString& id, bool aproveitar);
    void Voltar(const wxString& id); // para em digitacao. A contagem fica guardada
    wxString Quem(const wxString& id) const; // quem liberou e quem concluiu, e quando
    size_t QuantasLeituras(const wxString& id) const;

    // ---- Contagem

    struct Lido
    {
        wxString produto, sku, nome, unidade;
        wxString embalagem; // a unidade dela, se o codigo e o de uma
        Decimal fator = 1; // quantas unidades do produto ha nela
        wxString controle; // como em ClassCompra::Controle
    };
    // Pelo codigo de barras do produto ou de uma embalagem, pelo SKU ou pelo codigo do produto. Lanca ERPException se nao
    // achar, se for de mais de um, ou se ele nao tiver estoque proprio.
    Lido Ler(const wxString& codigo) const;
    Lido DoProduto(const wxString& produto) const;

    struct Leitura
    {
        wxString id; // vazio na nova, como o nome, a unidade, quem e quando
        wxString produto, codigo;
        wxString lote, validade; // em ISO
        Decimal quantidade; // na unidade do produto
        wxString nome, unidade, quem, quando;
    };
    void Registrar(const wxString& id, const Leitura& leitura);
    void Excluir(const wxString& id, const wxString& leitura);
    std::vector<Leitura> Leituras(const wxString& id) const; // as mais novas primeiro
    std::vector<wxString> Recontar(const wxString& id) const; // o nome dos produtos que foram mandados contar de novo

    // ---- Comparacao

    struct Linha
    {
        wxString lote, validade;
        Decimal nota, contado;
        wxString situacao; // o que aconteceu, para mostrar
    };
    struct Diferenca // de um produto
    {
        wxString produto, sku, nome, unidade;
        Decimal nota, contado;
        bool na_nota = true;
        std::vector<Linha> linhas;
        wxString recomendada; // vazio se o melhor for contar de novo
        wxString solucao; // C vale a contagem, N fica a nota. Vazio se ainda nao foi resolvida
    };
    std::vector<Diferenca> Concluir(const wxString& id); // de em conferencia para conferida
    std::vector<Diferenca> Diferencas(const wxString& id) const;
    void Resolver(const wxString& id, const std::vector<wxString>& produtos, const wxString& solucao);
    void ContarDeNovo(const wxString& id, const std::vector<wxString>& produtos); // volta para em conferencia

    // A compra com a quantidade no estoque e os lotes que entram mesmo, ao efetivar. Junta o que vai acontecer com cada
    // diferenca em "avisos". Lanca ERPException se alguma ainda nao foi resolvida.
    Json Entrada(const Json& compra, std::vector<wxString>& avisos) const;

private:
    struct Lote
    {
        wxString lote, fabricacao, validade;
        Decimal quantidade;
    };
    struct Produto // o que a nota diz e o que foi contado
    {
        Diferenca diferenca; // sem linhas se bate
        wxString controle;
        std::vector<Lote> nota, contados;
        bool sem_lotes = false; // a nota nao traz todos, e valem os da contagem
    };
    ClassDatabase& database;

    wxString SqlUsuario(void) const;
    wxString SqlTexto(const wxString& texto) const; // vazio e NULL
    void Prender(const wxString& id, const wxString& situacao, const wxString& mensagem); // ate o fim da transacao
    std::vector<Produto> Comparar(const Json& compra) const;
    void Comparar(Produto& produto) const;
    void LerSolucoes(const wxString& id, std::vector<Produto>& produtos) const;
    void GravarDiferencas(const wxString& id, const std::vector<Diferenca>& diferencas);
    void Distribuir(Json& compra, const Produto& produto) const;
};
