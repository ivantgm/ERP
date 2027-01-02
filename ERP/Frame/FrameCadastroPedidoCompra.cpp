#include "FrameCadastroPedidoCompra.h"
#include "FrameAnexosPedido.h"
#include "FramePesquisaPedidoCompra.h"
#include "Util.h"

using Json = FrameCadastroPedidoCompra::Json;
using Caminho = Json::json_pointer;

static const Caminho ITENS("/itens");
static const Caminho PREVISTAS("/financeiro/previstas");

FrameCadastroPedidoCompra::FrameCadastroPedidoCompra(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastroItensCompra(parent, "pedido_compra", database), pedido(*database)
{
    AdicionarBotao("&Duplicar", wxART_COPY, [this] { Duplicar(); });
    m_btnAnexos = AdicionarBotao("&Anexos...", wxART_FILE_OPEN, [this] { Anexos(); });
    SetSize(FromDIP(wxSize(1200, 760)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroPedidoCompra::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaPedidoCompra>(this, Database());
}

// ---- O pedido

void FrameCadastroPedidoCompra::AoLer(Json& registro)
{
    pedido.Completar(registro);
}

void FrameCadastroPedidoCompra::AoIniciar(Json& registro)
{
    if (!pronto.is_null()) {
        registro = pronto;
        plano_sugerido.clear(); // o que veio do outro foi escolhido
    }
    else {
        Comecar(registro);
    }
    if (Database()->Usuario() > 0) {
        registro["id_comprador"] = Database()->Usuario();
    }
}

void FrameCadastroPedidoCompra::AntesDeEditar(const Json& registro)
{
    plano_sugerido.clear(); // o que esta gravado foi escolhido
}

void FrameCadastroPedidoCompra::AoMudarModo(void)
{
    PanelJson* formulario = Formulario(); // refeito a cada registro
    formulario->SetFuncoesItem({ [this](const Caminho& lista, Json& item) {
            if (lista == ITENS) {
                pedido.CompletarItem(Formulario()->LerTela(), item);
            }
        },
        [this](const Caminho& lista, PanelJson& item) {
            if (lista == ITENS) {
                LigarItem(item);
            }
        } });
    formulario->AoMudar([this](const Caminho& campo) { Tentar(this, [&] { AoMudar(campo); }); });
    ContarAnexos();
}

void FrameCadastroPedidoCompra::AoMudar(const Caminho& campo)
{
    if (campo == Caminho("/empresa")) {
        TrocarEmpresa();
    }
    else if (campo == Caminho("/fornecedor")) {
        SugerirPlano();
    }
    Recalcular(campo);
}

void FrameCadastroPedidoCompra::Recalcular(const Caminho& campo)
{
    const bool valor = !campo.empty() && campo.parent_pointer() == Caminho("/valores");
    if (valor || campo == ITENS) {
        Json tela = Formulario()->LerTela();
        if (valor) {
            try {
                Formulario()->LerCampo(campo);
            }
            catch (const ERPException&) {
                return; // no meio da digitacao
            }
            ClassPedidoCompra::Rateio().MudouNoTotal(tela, campo);
        }
        ClassPedidoCompra::Calcular(tela);
        Formulario()->AtualizarItens(ITENS, tela.at("itens"));
        Formulario()->PreencherTela(tela);
    }
    if (valor || campo == ITENS || campo == Caminho("/data_entrega") || campo == Caminho("/financeiro/condicao_pagamento")) {
        Prever();
    }
}

void FrameCadastroPedidoCompra::Prever(void)
{
    Json tela = Formulario()->LerTela();
    const Json antes = tela.at(PREVISTAS);
    pedido.Completar(tela);
    if (tela.at(PREVISTAS) != antes) {
        Formulario()->TrocarItens(PREVISTAS, tela.at(PREVISTAS));
    }
}

void FrameCadastroPedidoCompra::CalcularItem(Json& item, const Caminho& campo)
{
    const Json tela = Formulario()->LerTela();
    ClassPedidoCompra::Rateio().MudouNoItem(item, campo);
    ClassPedidoCompra::CalcularItem(tela, item);
    if (campo == Caminho("/produto") || campo == Caminho("/fator")) {
        pedido.CompletarItem(tela, item);
    }
}

void FrameCadastroPedidoCompra::AntesDeGravar(Json& registro)
{
    for (const char* campo : { "obs_fornecedor", "obs_interna" }) {
        registro[campo] = TextoDoJson(registro.at(campo)).Strip(wxString::both).utf8_string();
    }
    for (Json& item : registro.at("itens")) {
        for (const char* campo : { "codigo_fornecedor", "unidade", "descricao", "observacao" }) {
            item[campo] = TextoDoJson(item.at(campo)).Strip(wxString::both).utf8_string();
        }
    }
    ClassPedidoCompra::Calcular(registro);
    pedido.Conferir(registro);
}

void FrameCadastroPedidoCompra::AoGravar(const Json& registro)
{
    compra.GravarLigacoes(registro);
}

// ---- Os botoes

void FrameCadastroPedidoCompra::Duplicar(void)
{
    pronto = pedido.Duplicar(Cadastro(), Registro());
    Incluir();
    pronto = nullptr;
}

void FrameCadastroPedidoCompra::Anexos(void)
{
    FrameAnexosPedido(this, Database(), Cadastro().Chave(Registro())).ShowModal();
    ContarAnexos();
}

void FrameCadastroPedidoCompra::ContarAnexos(void)
{
    const int quantos = GetModo() != Modo::Novo && TemRegistro() ? pedido.QuantosAnexos(Cadastro().Chave(Registro())) : 0;
    m_btnAnexos->SetLabel(quantos > 0 ? wxString::Format("&Anexos (%d)...", quantos) : wxString("&Anexos..."));
    m_btnAnexos->GetParent()->Layout();
}
