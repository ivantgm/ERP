#pragma once

#include "ClassCadastro.h"
#include "Decimal.h"
#include <map>
#include <string>
#include <vector>

// Devolucao de compra, do layout "devolucao_compra": o que ainda pode voltar ao fornecedor, as contas, as conferencias, e
// efetivar e desfazer. Ela parte dos itens de uma compra efetivada (ver ClassEfetivacaoCompra).
//
// Em digitacao (D), nada mudou no resto do ERP, e as outras devolucoes nao a contam. Efetivada (E), a mercadoria saiu do
// estoque, as parcelas em aberto da compra ficaram menores e o resto virou uma conta a receber do fornecedor. Desfazer a
// volta para digitacao. O preco do produto nao muda.
//
// Com a nota fiscal (ver ClassNotaDevolucao), ela passa por N, com o rascunho gerado, e A, com a nota autorizada, e e efetivada
// sozinha. Se nao der, fica em A, com o motivo em "falha": o local, os lotes e o financeiro podem ser mudados, e as quantidades
// e os valores nao, porque sao os da nota. Cancelar a nota a leva para C, que so fica no historico. As outras devolucoes contam a
// que esta em N, A e E.
//
// O que foi gravado aponta para ela: produto_estoque.id_devolucao_item, movimento_financeiro.id_devolucao e, em cada
// parcela abatida, devolucao_compra_abatimento.
//
// Os valores de um item sao a parte dele no item da compra, pela quantidade. A ultima devolucao fica com o que resta, e a
// soma de todas e igual a da nota.
//
// Em digitacao, o registro tem na tela todos os itens que podem voltar e todas as parcelas em aberto. So os que tem
// quantidade e valor sao gravados: ver Completar() e Enxugar().
class ClassDevolucaoCompra
{
public:
    using Json = ClassCadastro::Json;

    explicit ClassDevolucaoCompra(ClassDatabase& database) : database(database) {}

    // ---- O registro na tela

    // Uma devolucao nova, com os itens desta compra. Lanca ERPException se ela nao puder ser devolvida.
    Json Comecar(ClassCadastro& cadastro, const wxString& compra);
    // Poe nela tambem os itens desta outra compra, do mesmo fornecedor e da mesma empresa.
    void Juntar(ClassCadastro& cadastro, Json& registro, const wxString& compra);
    // Devolucao em digitacao que ja tem itens desta compra. Vazia se nao houver.
    wxString EmDigitacao(const wxString& compra) const;
    // Poe no registro lido do banco o que so existe na tela e, em digitacao, calcula tudo de novo.
    void Completar(ClassCadastro& cadastro, Json& registro);
    // A situacao ou a nota nao e mais a deste registro, lido antes.
    bool Mudou(const Json& registro) const;
    // Le de novo os itens da compra.
    void Esquecer(void) { origens.clear(); }

    // Os valores dos itens, os totais, e quanto e abatido e quanto fica a receber.
    void Calcular(Json& registro);
    void CalcularItem(Json& item);
    void DevolverTudo(Json& registro);
    void Zerar(Json& registro);
    void ListarLotes(Json& item) const;  // os que tem saldo no local dele, com os da compra primeiro
    void DividirLotes(Json& item) const; // a quantidade do item, na ordem da lista
    // Abate o total das parcelas, da que vence antes para a que vence depois. O de cada compra, antes nas parcelas dela.
    void Distribuir(Json& registro) const;

    // ---- Gravar

    void Enxugar(Json& registro) const; // tira o que ficou zerado
    void Conferir(const Json& registro); // o que impede de gravar. Lanca CampoException
    // Lanca ERPException se ela, como esta no banco, nao puder ser mudada. "acao" completa a mensagem, como "alterada". Com a nota
    // autorizada, ela ainda pode ser "alterada" e "efetivada".
    void ConferirSituacao(const wxString& id, const wxString& acao) const;

    // ---- Efetivar e desfazer

    struct Previa // o que vai acontecer, para a pessoa conferir
    {
        Json devolucao;
        size_t movimentos = 0; // de estoque
        std::vector<wxString> avisos;
    };
    // Lanca ERPException se ela nao puder ser efetivada.
    Previa Preparar(const wxString& id);
    // Lanca ERPException se algo mudou depois da previa, ou se o estoque ficaria negativo.
    void Efetivar(const Previa& previa);
    // Lanca ERPException se a conta a receber ja foi recebida, ou se uma parcela abatida foi paga ou remanejada.
    void Desfazer(const wxString& id);
    // Lanca ERPException se ela tem uma nota valendo. Devolve a situacao em que ela fica.
    wxString ConferirDesfazer(const wxString& id) const;
    wxString Quem(const wxString& id) const; // quem efetivou e quando, para a mensagem

    // ---- Nas outras telas

    // Lancam ERPException se o registro veio de uma devolucao. "acao" completa a mensagem, como "excluir".
    static void RecusarMovimento(ClassDatabase& database, const wxString& id, const wxString& acao);
    static void RecusarConta(ClassDatabase& database, const wxString& id, const wxString& acao);
    // Lanca ERPException se a compra tem uma devolucao efetivada.
    static void RecusarEstorno(ClassDatabase& database, const wxString& compra);

    // ---- Para a nota fiscal (ver ClassNotaDevolucao), dentro de uma Transacao de quem chama

    // As compras, os produtos e as parcelas ficam presos ate o fim da transacao.
    void Prender(const wxString& id);
    void GravarValores(const Json& registro); // os de agora: outra devolucao pode ter mudado a parte desta
    void EfetivarPresa(const Previa& previa);
    void DesfazerPresa(const wxString& id, const wxString& situacao); // em que ela fica

    using Valores = std::vector<Decimal>; // na ordem de Nomes(), no .cpp
    struct Origem // um item da compra
    {
        wxString id, compra, nota, produto, local;
        long posicao = 0;
        Decimal quantidade; // na nota
        Decimal entrou;     // no estoque: pode ser outra, se a compra foi conferida
        Decimal devolvida;  // nas outras devolucoes
        wxString custo;
        wxString pedidos;   // de compra, que este item atendeu
        Decimal do_pedido;  // o que pode voltar a faltar neles
        Valores valores;    // do item inteiro
        Valores devolvidos; // nas outras devolucoes
        Decimal Resta(void) const { return entrou - devolvida; }
        const Decimal& Desconto(void) const { return valores.at(1); }
    };
    const Origem& Procurar(const Json& item) const; // de um item do registro, depois de Completar()
    std::vector<wxString> Compras(const Json& registro) const; // dos itens dela

private:
    ClassDatabase& database;
    std::map<wxString, Origem> origens; // pelo id do item da compra

    void LerOrigens(const wxString& compra, const wxString& devolucao); // sem contar esta devolucao
    void IncluirItens(ClassCadastro& cadastro, Json& registro, const wxString& compra); // os que ainda podem voltar
    void Mostrar(ClassCadastro& cadastro, Json& item, const Origem& origem) const;
    void CompletarParcelas(ClassCadastro& cadastro, Json& registro) const;
    wxString NomeDaNota(const Json& registro) const;
    void ConferirItem(const Json& item, const Json& registro) const;
    void ConferirFinanceiro(const Json& registro) const;
    std::vector<wxString> Avisos(const Json& registro) const;

    void GravarEstoque(const Json& registro);
    void Abater(const Json& registro);
    void GravarConta(const Json& registro);
    void VoltarEstoque(const wxString& id);
    void VoltarParcelas(const wxString& id);
    void ExcluirConta(const wxString& id);
    wxString Descricao(const Json& registro) const; // para os historicos
    wxString Lista(const std::vector<wxString>& ids) const; // para o IN
    wxString SqlUsuario(void) const;
    wxString SqlTexto(const wxString& texto) const; // vazio e NULL
    wxString SqlExcluido(void) const;
};
