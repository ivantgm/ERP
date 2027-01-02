#pragma once

#include "ClassDevolucaoCompra.h"
#include "ClassImpostoDevolvido.h"

// A nota fiscal de uma devolucao de compra (ver ClassDevolucaoCompra): gera o rascunho, com a finalidade 4, e leva para a
// devolucao o que acontece com a nota.
//
// A nota aponta para a devolucao em nota_fiscal.id_devolucao e nota_fiscal_item.id_devolucao_item, e a devolucao, para a nota que
// vale, em id_nota_fiscal. So esta muda a devolucao: a que ficou sem resposta, com outra emitida no lugar, deixa de valer.
//
// Quem muda a situacao da nota chama daqui: NotaAutorizada() e NotaCopiada(), na mesma transacao, e NotaCancelada() e
// Acompanhar(), depois dela. Assim uma falha no estoque ou no financeiro nao desfaz o que a Sefaz ja registrou: a devolucao fica
// com o motivo, em "falha", e a pessoa resolve pela tela dela.
class ClassNotaDevolucao
{
public:
    using Json = ClassCadastro::Json;

    explicit ClassNotaDevolucao(ClassDatabase& database) : database(database) {}

    // ---- A compra digitada a mao: os impostos da nota de devolucao vem do XML da original, que ela nao tem

    struct Falta
    {
        wxString compra, nota, fornecedor;
    };
    // As compras da devolucao que ainda precisam do XML. O que ja esta no manifesto e guardado aqui mesmo. Lanca ERPException se
    // ele nao serve, ou se uma delas nao entrou com uma NF-e.
    std::vector<Falta> FaltaXML(const wxString& devolucao);
    void GuardarXML(const wxString& compra, const std::string& xml); // Lanca ERPException se nao for o da compra

    // Cria o rascunho da nota de uma devolucao em digitacao, e devolve o codigo dele. Lanca ERPException se nao puder.
    wxString Gerar(const wxString& devolucao);
    // Exclui o rascunho, e a devolucao volta para digitacao. Lanca ERPException se a nota ja foi enviada. Devolve false se ele era
    // a copia de uma que esta sem resposta: a devolucao fica com essa, ate a Sefaz dizer.
    bool Descartar(const wxString& devolucao);
    // A nota foi cancelada, e a devolucao nao acompanhou, como quando o programa fecha no meio.
    bool Atrasada(const wxString& devolucao) const;

    // Antes de gravar e de emitir. Lanca ERPException se a nota deixou de ser a da devolucao.
    void ConferirNota(const Json& nota) const;
    // Antes de emitir e de cancelar: faz o que vai acontecer com a devolucao, e volta tudo. Lanca ERPException se nao der.
    void EnsaiarAutorizacao(const wxString& nota);
    void EnsaiarCancelamento(const wxString& nota);

    void NotaAutorizada(const wxString& nota); // dentro da transacao que grava a autorizacao
    wxString Acompanhar(const wxString& nota); // efetiva a devolucao. Devolve o que aconteceu, para a mensagem
    wxString NotaCancelada(const wxString& nota); // idem, e fora de uma transacao
    void NotaCopiada(const wxString& anterior, const wxString& nova); // dentro da transacao
    void NotaExcluida(const wxString& nota); // dentro da transacao da exclusao, antes de ClassNotaFiscal::SoltarAnterior()

private:
    ClassDatabase& database;

    struct Ligada // a devolucao em que esta nota vale
    {
        wxString id, situacao; // vazios se nao houver
    };
    Ligada Procurar(const wxString& nota) const;
    Json Montar(ClassCadastro& cadastro, ClassDevolucaoCompra& regras, const Json& devolucao) const;
    wxString CFOP(const wxString& produto, bool com_st, bool mesmo_estado, bool mei) const; // o id
    void GravarFalha(const wxString& devolucao, const wxString& falha);
};
