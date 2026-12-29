#pragma once

#include "ClassDesenho.h"
#include "ClassEmail.h"
#include "ClassEventoNFe.h"
#include <memory>

// O que sai de uma NF-e ou NFC-e autorizada, a partir do que esta no banco: o DANFE, a carta de correcao, o cancelamento e o
// e-mail com eles. Da que esta em contingencia, so o DANFE.
class ClassDocumentoNFe
{
public:
    ClassDocumentoNFe(ClassDatabase& database, const wxString& nota);

    // Lancam ERPException se nao houver o que mostrar.
    std::unique_ptr<ClassDesenho> Danfe(void) const;
    std::unique_ptr<ClassDesenho> Evento(ClassEventoNFe::Tipo tipo) const;

    // O e-mail pronto, com todos os anexos que a nota tem. Quem envia pode mudar o que quiser.
    ClassEmail::Mensagem Email(void) const;
    // Envia pela conta da empresa e poe no historico da nota.
    void Enviar(const ClassEmail::Mensagem& mensagem, const ClassEmail::Executor& executor = nullptr) const;

private:
    ClassDatabase& database;
    wxString id, modelo, situacao, empresa, cliente, email, serie, numero, chave, data, total, ambiente, nome_empresa, texto_final, bobina;
    wxString Nome(void) const { return modelo == "65" ? "NFC-e" : "NF-e"; }
};
