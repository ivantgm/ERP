#pragma once

#include "ClassNotaFiscal.h"
#include <vector>

// Nota complementar (finNFe 2): so aumenta o que saiu a menos em uma nota ja autorizada, no preco, na quantidade ou
// em um imposto. Para diminuir, a nota e outra, a de credito, que o ERP ainda nao tem.
//
// Ela e uma nota como as outras, com a natureza da operacao dela e a chave da original na aba Referencias. No
// complemento de preco e no de imposto, a quantidade fica zerada: no de preco, o valor total do item e a diferenca, e
// no de imposto, zero. Os impostos seguem a original (ver ClassImposto).
class ClassComplemento
{
public:
    using Json = ClassNotaFiscal::Json;
    enum class Tipo { Preco, Quantidade, Imposto };

    explicit ClassComplemento(ClassDatabase& database) : database(database) {}

    // A natureza desta nota e de complementar.
    static bool EhComplementar(ClassDatabase& database, const Json& nota);

    // O preco deste item, como a pessoa o digitou na nota: com o IBS e a CBS, se foi assim.
    static Decimal Preco(const Json& item);
    static wxString PrecoNaTela(const Decimal& preco); // com 2 casas, ou mais se ele tiver

    // Lanca ERPException se esta nota, como esta no banco, nao puder ter uma complementar.
    void ConferirOriginal(const Json& original) const;

    // A nota complementar pronta para a tela, a partir de "nova", um registro vazio. "digitado" tem um numero para cada item
    // da original, e o zero deixa o item de fora: o preco certo, a quantidade que faltou ou, no de imposto, 1.
    // Lanca ERPException se nao sobrar nenhum item, ou se um valor nao servir.
    Json Criar(Json nova, const Json& original, Tipo tipo, const std::vector<Decimal>& digitado) const;

    // O que a Sefaz exige de uma complementar, e que da para saber antes. Lanca CampoException.
    void Conferir(const Json& nota) const;

private:
    ClassDatabase& database;

    wxString Natureza(const Json& original) const; // a primeira que serve
};
