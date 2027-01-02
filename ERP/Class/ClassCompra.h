#pragma once

#include "ClassCadastro.h"
#include "ClassRateio.h"
#include <optional>
#include <string>
#include <vector>

// Entrada de compra, do layout "compra": as contas e as conferencias que nao dependem da tela.
//
// O desconto, o frete, os impostos e os outros valores existem na nota e em cada item (ver ClassRateio).
//
// O custo de cada item parte do valor dos produtos, e as marcas compra_* da empresa dizem o que soma e o que
// diminui. O que foi digitado (custo_digitado) nao e calculado.
//
// A tabela fornecedor_produto liga o codigo e a unidade que o fornecedor usa ao produto do ERP. id_fornecedor e o
// codigo dele, igual a fornecedor.id_pessoa.
class ClassCompra
{
public:
    using Json = ClassCadastro::Json;

    explicit ClassCompra(ClassDatabase& database) : database(database) {}

    // Divide os valores da nota, soma os dos itens e calcula a quantidade no estoque e o custo de cada um.
    void Calcular(Json& compra);
    // O mesmo, mas so muda este item, que esta sendo digitado.
    void CalcularItem(Json compra, Json& item);
    // Le de novo as marcas da empresa.
    void Esquecer(void) { empresa_lida.clear(); }

    // Ver MudouNoTotal() e MudouNoItem() em ClassRateio.
    static bool MudouNaNota(Json& compra, const Json::json_pointer& campo);
    static bool MudouNoItem(Json& item, const Json::json_pointer& campo);

    // O que impede de gravar, mesmo ainda incompleta. Lanca CampoException ou, se a nota ja esta em uma compra
    // excluida, ExcluidoException.
    void Conferir(const Json& compra) const;
    // "restaurando" nao se importa com outra que esteja excluida.
    void ConferirRepetida(const Json& compra, bool restaurando = false) const;
    // O que falta para efetivar. Com a entrada da conferencia (ver ClassConferenciaCompra), os lotes sao os dela.
    std::vector<wxString> Pendencias(const Json& compra, const Json* entrada = nullptr) const;
    std::vector<wxString> Avisos(const Json& compra) const; // o que e estranho, mas nao impede
    // As partes de Conferir() que o pedido de compra tambem usa. "onde" e "nome" comecam a mensagem.
    void ConferirLocal(const Json& local, const wxString& empresa, const wxString& onde, const std::string& campo) const;
    void ConferirQuantidade(const Json& item, const wxString& nome) const; // e o produto, o fator e o valor
    void ConferirLigacoes(const Json& itens) const;
    static wxString NomeDoItem(const Json& item, size_t indice); // comeca a mensagem
    // Lanca ERPException se ela, como esta no banco, nao estiver em digitacao. "acao" completa a mensagem, como "alterada". Para
    // ser "efetivada", ela tambem pode estar conferida.
    void ConferirSituacao(const wxString& id, const wxString& acao) const;
    // Depois de gravar ou excluir, na mesma transacao: lanca ERPException se outra pessoa a efetivou, ou a liberou para conferencia, enquanto isso.
    void ConferirAberta(const wxString& id) const;

    struct Chave // o que ha dentro da chave de acesso
    {
        wxString modelo;
        wxString serie;
        wxString numero;
        wxString documento; // de quem emitiu, CNPJ ou CPF
    };
    static std::optional<Chave> LerChave(const wxString& chave); // vazio se ela nao for valida
    wxString FornecedorDoDocumento(const wxString& documento) const; // vazio se nao houver um so

    struct Ligacao
    {
        wxString produto;
        wxString codigo;
        wxString unidade;
        wxString descricao;
        wxString fator;
    };
    // O produto que o fornecedor chama por este codigo. Sem a unidade, so se ele tiver uma.
    std::optional<Ligacao> DoCodigo(const wxString& fornecedor, const wxString& codigo, const wxString& unidade) const;
    // Como o fornecedor chama este produto, se for de um jeito so.
    std::optional<Ligacao> DoProduto(const wxString& fornecedor, const wxString& produto) const;
    // O produto, ou a embalagem dele, com este codigo de barras, se for um so.
    std::optional<Ligacao> DoGTIN(const wxString& gtin) const;
    struct Produto
    {
        wxString nome;
        wxString unidade;
        wxString gtin;
        wxString ncm;
    };
    struct Controle
    {
        bool estoque; // false se ele nao controla
        wxString lote; // N sem, L por lote ou V por validade
    };
    Controle ControleDoProduto(const wxString& produto) const;
    std::optional<Produto> DadosDoProduto(const wxString& produto) const;
    // Quantas unidades do produto ha nesta unidade: 1 na dele e o da embalagem nas outras. Vazio se nao souber.
    wxString FatorDaUnidade(const wxString& produto, const wxString& unidade) const;
    // Inclui ou acerta as ligacoes dos itens com o codigo do fornecedor. Chame dentro da transacao.
    void GravarLigacoes(const Json& compra);

    bool AtualizaCusto(const wxString& empresa) const; // a marca dela, para um item novo
    // O unico local ativo da empresa, ou vazio.
    wxString LocalUnico(const wxString& empresa) const;

    // O plano de contas da ultima compra do fornecedor ou, sem ela, da ultima conta a pagar. Se nao houver, o das
    // mercadorias para revenda.
    wxString PlanoSugerido(const wxString& fornecedor) const;

private:
    struct Marcas // do cadastro da empresa
    {
        bool desconto, frete, seguro, outras, frete_a_parte, ipi, st, is, ibs_cbs, icms_credito, pis_cofins_credito;
    };
    ClassDatabase& database;
    wxString empresa_lida;
    Marcas marcas{};

    void LerMarcas(const wxString& empresa);
    Json Custo(const Json& item, const Decimal& frete_a_parte) const; // de cada unidade do produto
    void ConferirNota(const Json& compra) const;
    void ConferirItem(const Json& item, const wxString& nome, const wxString& empresa) const;
    void ConferirLotes(const Json& item, const wxString& nome) const;
    void PendenciasDosLotes(const Json& compra, std::vector<wxString>& pendencias) const;
    wxString SqlUsuario(void) const;
};
