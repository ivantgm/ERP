#pragma once

#include "ClassPedidoCompra.h"
#include <vector>

// O que acontece com um pedido de compra depois de digitado: o envio, a revisao, a confirmacao do fornecedor, o cancelamento e
// a reabertura. Cada um e uma linha de pedido_compra_evento, com quem fez e quando.
//
// A revisao sobe a cada mudanca no que o fornecedor ja recebeu, e tambem ao cancelar e reabrir. Enquanto ela for diferente de
// revisao_enviada, falta avisar o fornecedor (ver Aviso()).
class ClassControlePedido
{
public:
    using Json = ClassPedidoCompra::Json;

    explicit ClassControlePedido(ClassDatabase& database) : database(database) {}

    // O que falta avisar ao fornecedor. Vazio se nada.
    static wxString Aviso(const Json& pedido);

    // ---- Alterar

    void ConferirAlterar(const wxString& id) const; // lanca ERPException se a situacao nao deixar
    void ConferirExcluir(const wxString& id) const;
    // Lanca ERPException se outra pessoa enviou, revisou, confirmou ou cancelou o pedido depois de ele ser lido.
    void ConferirMesmo(const Json& lido) const;
    // Na transacao que gravou o pedido. Se ele ja tinha sido enviado, e mudou algo que o fornecedor ve, sobe a revisao e
    // devolve true. Os dois vem do banco.
    bool Revisar(const Json& antes, const Json& gravado);

    // ---- Enviar

    void ConferirEnvio(const Json& pedido) const; // o que impede
    static std::vector<wxString> Faltas(const Json& pedido); // o que so e estranho
    // O fornecedor recebeu este pedido, com este PDF. "texto" diz como.
    void RegistrarEnvio(const Json& pedido, const wxString& texto, const wxString& arquivo, const std::string& pdf);

    struct Confirmacao
    {
        wxString data;    // em ISO
        wxString numero;  // no sistema do fornecedor
        wxString entrega; // a nova previsao, do pedido; vazia se ninguem sabe
    };
    void ConferirConfirmar(const wxString& id) const;
    void Confirmar(const Json& lido, const Confirmacao& confirmacao);

    // ---- Cancelar

    void ConferirCancelar(const wxString& id) const;
    std::vector<size_t> Cancelaveis(const Json& pedido) const; // indices dos itens que ainda vao chegar
    // O que falta chegar destes itens. Com todos os que ainda vao chegar, e sem nada recebido, o pedido. Lanca ERPException se
    // um deles esta em uma entrada ainda nao efetivada. Devolve o que aconteceu com o adiantamento (ver ClassAdiantamento).
    wxString Cancelar(const Json& lido, const std::vector<size_t>& itens, const wxString& motivo);
    static bool PodeReabrir(const Json& pedido);
    // Desfaz o cancelamento do pedido ou, se ele nao esta cancelado, o dos itens.
    wxString Reabrir(const Json& lido); // idem

    // ---- Historico

    DataSet Historico(const wxString& id) const; // id, quando, quem, o que, revisao, texto e arquivo
    ClassPedidoCompra::Anexo LerEnviado(const wxString& evento) const; // o PDF

private:
    ClassDatabase& database;

    wxString Situacao(const wxString& id) const;
    wxString Prender(const Json& lido); // antes de mudar: quem chegar depois espera. Devolve o id
    void Mudar(const wxString& id, const wxString& valores);
    void Incluir(const wxString& id, const wxString& tipo, const wxString& texto, const wxString& revisao = wxString(), const wxString& arquivo = wxString(),
        const std::string& conteudo = std::string()); // sem a revisao, vale a atual
    wxString SqlUsuario(void) const;
};
