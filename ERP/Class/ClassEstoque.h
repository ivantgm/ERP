#pragma once

#include "ClassDatabase.h"
#include <map>
#include <tuple>

// Estoque dos produtos: o saldo e sempre a soma dos lancamentos da tabela produto_estoque, por
// produto, local e lote, e nunca e gravado. A saida e negativa.
//
// O kit e o composto nao tem lancamentos: o saldo deles e quantos dao para montar com o que ha
// no mesmo local, sem contar os lotes vencidos.
//
// A transferencia sao dois lancamentos do tipo T: a saida, que tem o local de destino, e a entrada
// nele, que aponta para a saida em id_transferencia. So a saida e editada; AcertarTransferencia()
// faz a entrada ficar igual.
class ClassEstoque
{
public:
    explicit ClassEstoque(ClassDatabase& database) : database(database) {}

    // Produto, local e lote, pelo id. Lote vazio e o do produto sem controle de lote.
    using Lugar = std::tuple<wxString, wxString, wxString>;

    double Saldo(const Lugar& lugar) const;
    // Onde o registro da tabela "produto", "local_estoque" ou "produto_lote" tem saldo, com quanto,
    // para a mensagem; vazio se em nenhum lugar.
    wxString OndeTemSaldo(const wxString& tabela, const wxString& id) const;
    // Lote que deve sair primeiro deste local: o que vence antes, e um vencido so se nao houver
    // outro. Vazio se nenhum tiver saldo.
    wxString LoteParaSair(const wxString& produto, const wxString& local) const;

    // Entrada da transferencia desta saida. Se ela deixou de ser uma transferencia, ou foi
    // excluida, a entrada tambem e. Chame dentro da transacao que gravou a saida.
    void AcertarTransferencia(const wxString& saida);

    // Para nao deixar o estoque negativo: Guardar() os lugares antes de gravar e, dentro da
    // transacao, Conferir(). Lanca ERPException se um deles diminuiu e ficou menor que zero.
    void Esquecer(void) { antes.clear(); } // os guardados ate agora
    void Guardar(const Lugar& lugar);
    void Conferir(void) const;

    // Consulta do saldo. "disponivel" e o que nao esta vencido.
    enum class Agrupar { Lote, Local, Produto };
    // Colunas: id, sku, nome, un, local, lote, validade, saldo, disponivel e a_receber, sem as que o
    // agrupamento nao usa, e no fim id_local e id_lote, para desempatar a ordem. "a_receber" e o que
    // falta chegar dos pedidos de compra: no local de entrega deles e ainda sem lote. "zerados" traz tambem o que nao tem
    // saldo nem nada a receber.
    wxString SqlSaldos(Agrupar agrupar, bool zerados) const;

    // Numero com ponto ou virgula. false se nao for um numero, ou se estiver vazio.
    static bool LerNumero(wxString texto, double& numero);
    static wxString Mostrar(double quantidade); // ate 3 casas

private:
    ClassDatabase& database;
    std::map<Lugar, double> antes;

    wxString SqlHoje(void) const;
    wxString Nome(const wxString& tabela, const wxString& coluna, const wxString& id) const;
};
