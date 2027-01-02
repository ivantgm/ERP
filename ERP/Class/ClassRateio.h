#pragma once

#include "Decimal.h"
#include <functional>
#include <string>
#include <vector>

// Os valores que existem em um documento e em cada item dele, como o desconto, o frete e os impostos da entrada de compra e
// do pedido de compra.
//
// O que a pessoa digita no documento fica com o nome em "rateados", e e dividido entre os itens, conforme o valor de cada
// um; o que nao esta la e a soma deles. O registro tem "rateados", "valores" (com v_produtos e v_total) e "itens", cada um com
// "posicao", "mudou", "quantidade", "valor_unitario", "valor_total", "fator" e "quantidade_estoque".
class ClassRateio
{
public:
    using Json = nlohmann::ordered_json;

    struct Valor
    {
        std::string no_total; // em "valores"
        Json::json_pointer no_item;
        bool diminui = false;
    };
    explicit ClassRateio(std::vector<Valor> valores) : valores(std::move(valores)) {}

    const std::vector<Valor>& Valores(void) const { return valores; }

    // A pessoa mudou um destes valores no documento, que passa a ser dividido, ou em um item, e o documento volta a ser a
    // soma. Devolvem false, sem fazer nada, se for outro campo. O do item so vale para o documento no proximo Calcular(),
    // depois de ele ser salvo na lista.
    bool MudouNoTotal(Json& registro, const Json::json_pointer& campo) const;
    bool MudouNoItem(Json& item, const Json::json_pointer& campo) const;

    // Divide os valores do documento, soma os dos itens e calcula o valor total e a quantidade no estoque de cada um.
    void Calcular(Json& registro) const;
    // Chama a funcao com este item, que esta sendo digitado, dentro do registro, e so muda ele.
    static void CalcularItem(Json registro, Json& item, const std::function<void(Json&)>& calcular);

    // A parte de cada item. O que se arredonda em um vai para o seguinte, e a soma e sempre igual ao total.
    static std::vector<Decimal> Dividir(const Json& itens, const Decimal& total);

    // Lanca CampoException se um valor do documento for negativo.
    void Conferir(const Json& registro) const;

private:
    std::vector<Valor> valores;
};
