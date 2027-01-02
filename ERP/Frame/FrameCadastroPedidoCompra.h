#pragma once

#include "ClassControlePedido.h"
#include "ClassRecebimentoPedido.h"
#include "FrameCadastroItensCompra.h"
#include <wx/infobar.h>

// Pedidos de compra (ver ClassPedidoCompra). O numero dele e o codigo, um so para todas as empresas.
//
// Os totais e as parcelas previstas sao calculados enquanto a pessoa digita. O botao Duplicar comeca outro com os mesmos
// itens, e o Anexos guarda os arquivos dele (ver FrameAnexosPedido).
//
// O botao Grade de produtos, em cima dos itens, digita as quantidades por cor e tamanho (ver FrameGradePedido).
//
// Imprimir e E-mail usam o ClassDocumentoPedido. O que acontece depois do envio fica no botao Mais (ver ClassControlePedido).
// Mais > Adiantamento lanca o sinal pago ao fornecedor (ver ClassAdiantamento).
// Gerar entrada comeca, na tela da entrada de compra, uma com o que falta chegar (ver ClassRecebimentoPedido).
class FrameCadastroPedidoCompra : public FrameCadastroItensCompra
{
public:
    FrameCadastroPedidoCompra(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AoLer(Json& registro) override;
    void AoIniciar(Json& registro) override;
    void AntesDeEditar(const Json& registro) override;
    void AoMudarModo(void) override;
    void AntesDeGravar(Json& registro) override;
    void AoGravar(const Json& registro) override;
    void Gravar(void) override;
    void AntesDeExcluir(const Json& registro) override;
    void CalcularItem(Json& item, const Json::json_pointer& campo) override;

private:
    ClassPedidoCompra pedido;
    ClassControlePedido controle;
    ClassRecebimentoPedido recebimento;
    Json pronto; // com o que o proximo Novo comeca
    bool revisado = false; // por este Gravar
    wxButton* m_btnAnexos;
    wxButton* m_btnMais;
    wxInfoBar* m_aviso; // falta avisar o fornecedor

    void AoMudar(const Json::json_pointer& campo);
    void Recalcular(const Json::json_pointer& campo);
    void Prever(void); // as parcelas
    void Grade(void); // digita as quantidades dos produtos de uma familia
    void Duplicar(void);
    void Anexos(void);
    void ContarAnexos(void); // no botao
    void Adiantamentos(void);

    void Imprimir(void);
    bool PodeEnviar(void); // pergunta, se faltar algo
    void EnviarEmail(void);
    void MarcarEnviado(void);
    void Confirmacao(void);
    void Cancelar(void);
    void Reabrir(void);
    void GerarEntrada(void);
    void Entradas(void);
    void AbrirNaEntrada(const wxString& texto); // pela janela principal (ver FrameCadastroCompra::AbrirPedido)
    void MostrarMais(void);
};
