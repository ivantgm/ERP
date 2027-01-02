#pragma once

#include "ClassPedidoCompra.h"
#include "FrameCadastroItensCompra.h"

// Pedidos de compra (ver ClassPedidoCompra). O numero dele e o codigo, um so para todas as empresas.
//
// Os totais e as parcelas previstas sao calculados enquanto a pessoa digita. O botao Duplicar comeca outro com os mesmos
// itens, e o Anexos guarda os arquivos dele (ver FrameAnexosPedido).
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
    void CalcularItem(Json& item, const Json::json_pointer& campo) override;

private:
    ClassPedidoCompra pedido;
    Json pronto; // com o que o proximo Novo comeca
    wxButton* m_btnAnexos;

    void AoMudar(const Json::json_pointer& campo);
    void Recalcular(const Json::json_pointer& campo);
    void Prever(void); // as parcelas
    void Duplicar(void);
    void Anexos(void);
    void ContarAnexos(void); // no botao
};
