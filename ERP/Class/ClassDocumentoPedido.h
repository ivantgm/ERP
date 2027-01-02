#pragma once

#include "ClassDesenho.h"
#include "ClassEmail.h"
#include "ClassPedidoCompra.h"
#include <memory>

// O que o fornecedor recebe de um pedido de compra, como ele esta no banco: o PDF e o e-mail com ele. Sai sem o que foi
// cancelado, com os nomes desses itens no fim. A observacao interna e o motivo do cancelamento nunca saem.
class ClassDocumentoPedido
{
public:
    using Json = ClassPedidoCompra::Json;

    ClassDocumentoPedido(ClassDatabase& database, const wxString& id); // lanca ERPException se ele nao existir mais

    const Json& Pedido(void) const { return pedido; } // como foi lido
    wxString Arquivo(void) const; // nome do PDF

    std::unique_ptr<ClassDesenho> Desenhar(void) const;

    // O e-mail pronto, que a pessoa pode mudar antes de enviar.
    ClassEmail::Mensagem Email(void) const;
    // Envia pela conta da empresa, e registra o envio (ver ClassControlePedido).
    void Enviar(const ClassEmail::Mensagem& mensagem, const ClassEmail::Executor& executor = nullptr) const;
    void MarcarEnviado(void) const; // por outro meio, como o WhatsApp

private:
    ClassDatabase& database;
    Json pedido;
};
