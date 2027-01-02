#pragma once

#include "ClassCadastro.h"
#include <map>
#include <random>
#include <utility>
#include <vector>

// Ferramentas > Experimentais > Povoar Aleatorio: inclui registros inventados, ao menos 5 em
// cada tabela, para testar o ERP. Ficam de fora as que ja vem com dados oficiais, como ncm, cfop,
// municipio, cest e as de aliquotas, e a unidade. Tabela nova entra tambem aqui.
//
// Grava pela ClassCadastro, como as telas. O que so a tela confere ou monta, no AntesDeGravar()
// dela, precisa sair certo daqui, como o caminho da categoria.
class ClassPovoar
{
public:
    explicit ClassPovoar(ClassDatabase& database);

    // Devolve quantos registros entraram em cada tabela, uma por linha. Lanca ERPException se um
    // falhar, e os que ja entraram continuam. Pode ser chamado de novo: inclui outros.
    wxString Povoar(void);

private:
    using Json = ClassCadastro::Json;
    using Textos = std::vector<wxString>;

    ClassDatabase& database;
    std::mt19937 sorteio;
    std::vector<std::pair<wxString, int>> totais;
    std::vector<Json> ceps;    // incluidos agora, para os enderecos
    std::vector<Json> pessoas; // para os dependentes
    std::vector<Json> categorias, marcas, familias, familias_tributarias; // para os produtos
    std::map<int, Json> grupos; // id do grupo de cada bit de grupo.cadastro
    std::vector<Json> empresas;                       // para os locais de estoque
    std::vector<Json> com_lote, sem_lote;             // produtos, para o estoque
    std::vector<Json> locais, lotes;                  // e os lotes, na ordem de com_lote
    std::vector<Json> fornecedores;                   // para as compras
    Json sem_controle;                                // produto que nao controla estoque

    int Entre(int minimo, int maximo);
    double Valor(int minimo, int maximo); // com centavos
    std::string Data(int ano_minimo, int ano_maximo);
    std::string DiasAtras(int minimo, int maximo); // negativo = depois de hoje
    wxString Digitos(int quantidade);
    const wxString& Um(const Textos& opcoes);
    Textos Embaralhar(Textos opcoes);
    std::string CPF(void);
    std::string CNPJ(void);

    bool Existe(const wxString& tabela, const wxString& coluna, const wxString& valor);
    // O proprio texto ou, se a tabela ja o tiver, ate em um excluido, ele com um numero no fim.
    wxString Livre(const wxString& tabela, const wxString& coluna, const wxString& texto, const wxString& separador = " ");
    Json Sortear(const wxString& tabela);                          // id de um registro
    Json Procurar(const wxString& tabela, const wxString& filtro); // id do primeiro; lanca se nao houver
    void Somar(const wxString& tabela, size_t quantidade = 1);
    Json Incluir(ClassCadastro& cadastro, const wxString& tabela, const Json& registro);

    void Grupos(void);
    void Usuarios(void);
    void CEPs(void);
    void Categorias(void);
    void Marcas(void);
    Json Foto(const wxString& texto, bool costas);
    void FamiliasProdutos(void);
    void Naturezas(void);
    void FamiliasTributarias(void);
    // Campos comuns a todos os tipos de produto.
    Json NovoProduto(ClassCadastro& cadastro, const wxString& nome, const char* tipo, const wxString& unidade);
    void Produtos(void);

    // Os campos de pessoa, com endereco, telefone, e-mail e conta corrente. "fantasia" so na juridica.
    void PreencherPessoa(ClassCadastro& cadastro, Json& registro, const wxString& nome, const wxString& fantasia, bool juridica);
    Json IncluirPessoa(ClassCadastro& cadastro, const wxString& tabela, const Json& registro);
    void Pessoas(void);
    void Clientes(void);
    void Fornecedores(void);
    void Transportadoras(void);
    void Vendedores(void);
    void Empresas(void);

    void Locais(void);
    void Lotes(void);
    void Movimentos(void);
    void CondicoesPagamento(void);
    void PedidosCompra(void); // um de cada fornecedor, com a entrega para os proximos dias
    void ReceberPedido(const wxString& pedido, bool efetivar);
    void Compras(void); // em digitacao, com os produtos de cada fornecedor
    void DevolucoesCompra(void); // das compras efetivadas
    Json IncluirProduto(ClassCadastro& cadastro, const Json& registro); // com a primeira linha do historico de precos
    void ContasCorrentes(void);
    void CentrosCusto(void);
    void ContasPagarReceber(void);
    void CaixaEBancos(void);
    void ExtratosDoBanco(void);
    void Remanejamentos(void);
    void Manifesto(void); // notas recebidas, so com o resumo
    void NumerosSemUso(void); // das notas
    void NotasFiscais(void); // rascunhos, com os impostos em parte dos itens
};
