#pragma once

#include "ClassCompra.h"
#include "LeitorNFe.h"
#include <map>
#include <memory>

// Preenche uma entrada de compra, ou o cadastro que falta para ela, com o XML da nota do fornecedor.
//
// O que veio da nota a pessoa so confere. Ela completa o produto, o fator, os lotes, o local e as parcelas. O XML fica
// em compra.xml, e e por ele que a tela sabe que a compra foi importada.
//
// Cada item da compra e um det da nota, na mesma ordem: o indice, a partir de 0, vale para os dois.
class ClassImportadorCompra
{
public:
    using Json = ClassCompra::Json;
    static constexpr size_t MAXIMO_XML = 10 * 1024 * 1024; // do arquivo

    // Lanca ERPException se nao for o XML de uma NF-e.
    ClassImportadorCompra(ClassDatabase& database, const std::string& xml);
    // A nota que esta gravada em uma compra. Nulo se ela foi digitada.
    static std::unique_ptr<ClassImportadorCompra> DaCompra(ClassDatabase& database, const wxString& compra);

    // Lanca ERPException se a nota nao pode entrar: sem autorizacao, cancelada, de outra empresa, que nao e de compra
    // ou que ja esta em uma compra. Se essa foi excluida, ExcluidoException.
    void Conferir(void) const;
    bool Homologacao(void) const { return nota.ide.Texto("tpAmb") == "2"; } // sem valor fiscal
    wxString Nome(void) const; // "nota 123, de "Fornecedor""

    wxString Fornecedor(void) const; // vazio se ainda nao tem cadastro
    // Para o cadastro dele. Se a pessoa ja existe, como um cliente, aproveita o cadastro dela.
    void PreencherFornecedor(Json& registro) const;
    bool EhDoFornecedor(const wxString& fornecedor) const; // com o mesmo CNPJ ou CPF

    // A compra inteira, com o produto dos itens que o ERP reconhece. "cadastro" e o da compra.
    void Preencher(const ClassCadastro& cadastro, Json& compra, const wxString& fornecedor);
    // O que e estranho na nota, depois de Preencher().
    const std::vector<wxString>& Avisos(void) const { return avisos; }
    // Falso se a soma dos itens nao da o total da nota: ai os valores precisam ficar livres, para a pessoa acertar.
    bool Bate(void) const { return bate; }

    void PreencherProduto(Json& registro, size_t indice) const; // para o cadastro de um produto novo
    // Poe o produto no item, com o fator e os lotes na unidade dele.
    void PorProduto(const ClassCadastro& cadastro, Json& item, size_t indice, const wxString& produto) const;
    // O item sem produto fica com o de outro que tem o mesmo codigo e a mesma unidade.
    void CompletarIguais(const ClassCadastro& cadastro, Json& itens) const;
    // O pedido de compra, e o item dele, que a nota cita em cada item: xPed e nItemPed. Vazios se nao citar.
    std::vector<std::pair<wxString, wxString>> PedidosCitados(void) const;
    Decimal Fator(size_t indice, const wxString& produto) const { return LerFator(indice, produto).valor; }
    // Os lotes do item, que estavam na conta de um fator, na de outro.
    Json Lotes(size_t indice, const Json& atuais, const Decimal& de, const Decimal& para) const;

    void GravarXML(const wxString& compra) const; // dentro da transacao

    // ---- A compra digitada a mao, e efetivada, que so precisa do XML para a nota de devolucao (ver ClassNotaDevolucao)

    // O item do XML, a partir de 0, de cada item da compra, pelo id. Lanca ERPException se a nota nao e a desta compra, ou se
    // o que foi digitado nao e o que esta nela.
    std::map<wxString, size_t> LigarItens(const wxString& compra) const;
    // Em outra coluna: com o XML em "xml", a tela da compra a trata como importada. A que estava sem a chave fica com a do XML.
    void GravarXMLDevolucao(const wxString& compra) const;

    // ---- Produtos que vieram com lote na nota, mas estao sem controle de lote no cadastro

    struct SemControle
    {
        wxString produto;
        wxString nome;
        bool validade; // todos os lotes dele tem
    };
    // So os que podem passar a ter o controle: os que ainda nao tem estoque.
    std::vector<SemControle> ProdutosSemControle(const Json& itens) const;
    void LigarControle(const std::vector<SemControle>& produtos) const;

private:
    struct FatorLido
    {
        Decimal valor;
        bool certo; // falso se as unidades sao diferentes, e nada diz quanto vem em cada uma
    };
    ClassDatabase& database;
    ClassCompra regras;
    std::string xml;
    LeitorNFe::Nota nota;
    bool deson_no_total = false; // o ICMS desonerado diminuiu o total, mesmo sem o XML dizer
    bool bate = false;
    std::vector<wxString> avisos;

    wxString Documento(const LeitorNFe::Grupo& pessoa) const;
    wxString Empresa(void) const;
    void ConferirNota(void) const; // Conferir(), menos se ela ja esta em uma compra
    Json LerItem(const ClassCadastro& cadastro, size_t indice) const;
    void LerValores(const LeitorNFe::Grupo& det, Json& item) const;
    Decimal SomaDosItens(void) const;
    wxString ProdutoDaNota(size_t indice, const wxString& fornecedor) const; // vazio se nao houver um so
    FatorLido LerFator(size_t indice, const wxString& produto) const;
    Json LotesDaNota(size_t indice, const Decimal& fator) const;
    void PreencherFinanceiro(const ClassCadastro& cadastro, Json& compra);
    void AvisarItem(const Json& item, size_t indice);
    wxString IdDaUnidade(const wxString& sigla) const;
    wxString SqlUsuario(void) const;
};
