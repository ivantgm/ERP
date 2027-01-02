#pragma once

#include "ClassCompra.h"
#include "ClassParcelas.h"
#include "ClassRateio.h"
#include <vector>

// Pedido de compra, do layout "pedido_compra": o que se combina com o fornecedor antes de a mercadoria chegar. Nao mexe no
// estoque e, no financeiro, so lanca o adiantamento (ver ClassAdiantamento).
//
// O desconto, o frete e os impostos existem no pedido e em cada item (ver ClassRateio).
//
// A entrega de cada parte do pedido e, nesta ordem, a programada no item, a do item ou a do pedido. As entregas programadas
// ficam em JSON em pedido_compra_item.entregas, e a primeira vai tambem para data_entrega do item, para as consultas.
//
// As parcelas previstas nunca sao gravadas: dependem das entregas e da condicao de pagamento, que podem mudar.
class ClassPedidoCompra
{
public:
    using Json = ClassCadastro::Json;

    explicit ClassPedidoCompra(ClassDatabase& database) : database(database) {}

    static const ClassRateio& Rateio(void);

    // Poe a entrega dos itens programados, divide os valores do pedido e soma os dos itens.
    static void Calcular(Json& pedido);
    static void CalcularItem(const Json& pedido, Json& item); // so muda este, que esta sendo digitado
    static void CalcularFalta(const Json& pedido, Json& item); // o que ainda vai chegar, pelo recebido (ver ClassRecebimentoPedido)

    // O que impede de gravar. Lanca CampoException.
    void Conferir(const Json& pedido) const;

    // O pedido sem o que foi cancelado: o item cancelado inteiro sai, e o que foi em parte fica com a parte dele nos valores.
    static Json Vigente(const Json& pedido);

    static Decimal TotalDoItem(const Json& item); // com a parte dele no desconto, no frete e nos impostos
    // Quanto entra em cada dia, em valor, com os impostos, menos o que foi cancelado. Sem a data, fica de fora. Em ordem.
    static std::vector<ClassParcelas::Parcela> Entregas(const Json& pedido);
    // O que deve ser pago: cada entrega pela condicao de pagamento, contada do dia dela. Sem a condicao, uma parcela
    // no proprio dia. Em ordem, com um so valor em cada dia.
    std::vector<ClassParcelas::Parcela> Previstas(const Json& pedido) const;

    // Preenchem os campos que nao sao gravados.
    void Completar(Json& pedido) const; // as parcelas previstas
    void CompletarItem(const Json& pedido, Json& item) const; // os ultimos precos
    // Um pedido novo, de hoje, com os itens e as condicoes deste. As entregas ficam a mesma distancia do dia do pedido.
    Json Duplicar(ClassCadastro& cadastro, const Json& pedido) const;

    // ---- Arquivos ligados ao pedido, como a proposta do fornecedor. O conteudo so e lido para abrir.
    static const int MAXIMO_ANEXO = 10 * 1024 * 1024; // bytes
    struct Anexo
    {
        wxString nome;
        std::string conteudo;
    };
    DataSet Anexos(const wxString& pedido) const; // id, nome, tamanho, quem e quando
    int QuantosAnexos(const wxString& pedido) const;
    // O mesmo arquivo so entra uma vez em cada pedido, mesmo com outro nome. Lanca ExcluidoException se ele foi excluido
    // deste pedido, com o anexo para o RestaurarAnexo().
    void IncluirAnexo(const wxString& pedido, const wxString& arquivo);
    void RestaurarAnexo(const wxString& id);
    Anexo LerAnexo(const wxString& id) const;
    void ExcluirAnexo(const wxString& id);

private:
    ClassDatabase& database;

    void ConferirItem(const Json& item, const wxString& nome, const wxString& pedido_em) const;
    struct Preco
    {
        wxString fornecedor; // id
        wxString texto;
    };
    // Da ultima compra efetivada deste produto, deste fornecedor ou, vazio, de qualquer um.
    Preco UltimoPreco(const wxString& produto, const wxString& fornecedor, const Json& item) const;
    wxString SqlUsuario(void) const;
    void ConferirAnexo(const wxString& pedido, const wxString& nome, size_t tamanho, const wxString& hash); // se ja esta nele
};
