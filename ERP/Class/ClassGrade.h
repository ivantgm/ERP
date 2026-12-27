#pragma once

#include "ClassCadastro.h"
#include <map>
#include <set>
#include <vector>

// Gerador de grade: cria um produto para cada combinacao dos valores das opcoes de uma familia,
// como Azul e M, que ainda nao existe. O que for de um produto excluido e restaurado, e nao
// criado de novo.
//
// Os produtos novos copiam os dados de um modelo, que e outro produto da familia, menos o que e de
// cada um: SKU, GTIN, codigos de barras e da balanca, fotos e FCI. Sem modelo, ficam so com os
// dados comuns, e o resto se completa no cadastro de produtos.
class ClassGrade
{
public:
    using Json = ClassCadastro::Json;
    using Textos = std::vector<wxString>;

    static const size_t MAXIMO = 500; // combinacoes de uma vez

    // Lanca ERPException se a familia nao tiver nenhuma opcao.
    ClassGrade(ClassDatabase& database, const wxString& familia);

    struct Opcao
    {
        wxString nome;
        Textos valores; // os que os produtos da familia ja tem
    };
    const std::vector<Opcao>& Opcoes(void) const { return opcoes; }
    const wxString& NomeFamilia(void) const { return nome; }

    // O que vale para todos os produtos novos.
    struct Comum
    {
        wxString modelo; // id, ou vazio
        wxString unidade; // id
        wxString controle_lote;
        wxString preco_venda; // com ponto, ou vazio
    };
    struct Modelo
    {
        wxString titulo;
        Comum comum;
        wxString inicio_sku;
    };
    // Os produtos que servem de modelo, e no fim nenhum.
    const std::vector<Modelo>& Modelos(void) const { return modelos; }

    struct Item
    {
        Textos valores; // um de cada opcao
        wxString sku;
        wxString nome;
        wxString existente; // SKU do produto que ja tem esta combinacao, ou vazio
        wxString excluido;  // id do produto excluido que tem esta combinacao, ou vazio
        wxString situacao;
        bool criar = true;  // ou restaurar
    };
    // Uma lista de valores para cada opcao. Ignora os vazios e os repetidos. Lanca ERPException se
    // passar do maximo.
    std::vector<Item> Combinar(const std::vector<Textos>& valores, const wxString& inicio_sku) const;
    // Lanca ERPException se o SKU nao servir para um produto novo.
    void ConferirSKU(const wxString& sku) const;

    struct Resultado
    {
        size_t criados = 0;
        size_t restaurados = 0;
    };
    // Um por um, os que tem "criar": se um falhar, lanca ERPException, e os de antes continuam.
    Resultado Criar(const std::vector<Item>& itens, const Comum& comum);

private:
    struct Existente
    {
        wxString id;
        wxString sku;
        Textos valores;
        wxString exclusao; // quem e quando; vazio se nao foi excluido
    };

    ClassDatabase& database;
    wxString familia; // id
    wxString nome;
    std::vector<Opcao> opcoes;
    std::vector<Modelo> modelos;
    std::map<wxString, Existente> existentes; // pela combinacao, como em Combinacao()
    std::set<wxString> skus;                  // de todos os produtos, tambem os excluidos, em minusculas

    static wxString Combinacao(const Textos& valores); // sem diferenciar acentos nem maiusculas
    static wxString Codigo(const wxString& valor);     // como o valor entra no SKU
    void LerExistentes(void);
    void LerModelos(void);
    Json NovoProduto(ClassCadastro& cadastro, const Comum& comum) const;
};
