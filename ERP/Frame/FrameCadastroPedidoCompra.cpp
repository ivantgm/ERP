#include "FrameCadastroPedidoCompra.h"
#include "ClassDocumentoPedido.h"
#include "ClassMenu.h"
#include "ClassUsuario.h"
#include "Envelope.h"
#include "FrameAdiantamentosPedido.h"
#include "FrameAnexosPedido.h"
#include "FrameCancelarPedido.h"
#include "FrameConfirmacaoPedido.h"
#include "FrameEmail.h"
#include "FrameEntradasPedido.h"
#include "FrameEspera.h"
#include "FrameGradePedido.h"
#include "FrameHistoricoPedido.h"
#include "FrameImpressao.h"
#include "FramePesquisaPedidoCompra.h"
#include "Util.h"

using Json = FrameCadastroPedidoCompra::Json;
using Caminho = Json::json_pointer;

static const Caminho ITENS("/itens");
static const Caminho PREVISTAS("/financeiro/previstas");

enum { ID_MarcarEnviado = wxID_HIGHEST + 1, ID_Confirmacao, ID_Cancelar, ID_Reabrir, ID_Adiantamentos, ID_Entradas, ID_Historico };

FrameCadastroPedidoCompra::FrameCadastroPedidoCompra(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastroItensCompra(parent, "pedido_compra", database), pedido(*database), controle(*database), recebimento(*database)
{
    AdicionarBotao("&Duplicar", wxART_COPY, [this] { Duplicar(); });
    m_btnAnexos = AdicionarBotao("&Anexos...", wxART_FILE_OPEN, [this] { Anexos(); });
    AdicionarBotao("Im&primir...", wxART_PRINT, [this] { Imprimir(); });
    AdicionarBotao("E-&mail...", wxART_FILE_SAVE_AS, [this] { EnviarEmail(); })->SetBitmap(wxBitmap(ENVELOPE));
    AdicionarBotao("Gerar en&trada...", wxART_GO_FORWARD, [this] { GerarEntrada(); })->Show(ClassUsuario(*database).Pode("entrada_compra"));
    m_btnMais = AdicionarBotao("Mai&s", wxART_GO_DOWN, [this] { MostrarMais(); });
    m_aviso = new wxInfoBar(PainelCliente()->GetParent());
    PainelCliente()->GetParent()->GetSizer()->Insert(1, m_aviso, 0, wxEXPAND);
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
    recebimento.CompletarPedido(registro);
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
    controle.ConferirAlterar(Cadastro().Chave(registro));
    if (TextoDoJson(registro.at("situacao")) != "D" && !ClassUsuario(*Database()).Pode("alterar_pedido_enviado")) {
        throw ERPException(L"Este pedido já foi enviado ao fornecedor, e seu usuário não tem permissão para alterar.");
    }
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
    formulario->AdicionarBotao(ITENS, "Grade de pr&odutos...", wxART_REPORT_VIEW, [this] { Grade(); });
    formulario->AoMudar([this](const Caminho& campo) { Tentar(this, [&] { AoMudar(campo); }); });
    if (GetModo() == Modo::Edicao && TextoDoJson(Registro().at("situacao")) != "D") {
        formulario->Bloquear(Caminho("/empresa")); // com outro fornecedor, e outro pedido
        formulario->Bloquear(Caminho("/fornecedor"));
    }
    ContarAnexos();
    const wxString aviso = GetModo() == Modo::Edicao && TextoDoJson(Registro().at("situacao")) != "D" ?
        wxString(L"O fornecedor já recebeu este pedido. O que você mudar vira uma revisão, que precisa ser enviada de novo.") :
        GetModo() == Modo::Consulta && TemRegistro() ? ClassControlePedido::Aviso(Registro()) : wxString();
    if (!aviso.empty()) {
        m_aviso->ShowMessage(aviso, wxICON_WARNING);
    }
    else if (m_aviso->IsShown()) {
        m_aviso->Dismiss();
    }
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
    if (GetModo() == Modo::Edicao) {
        controle.ConferirMesmo(Registro());
    }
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
    if (GetModo() == Modo::Edicao) {
        recebimento.ConferirRevisao(Registro(), registro);
        revisado = controle.Revisar(Registro(), registro);
        recebimento.AtualizarSituacao(Cadastro().Chave(registro));
        if (ClassAdiantamento::Total(registro) < ClassAdiantamento::Total(Registro())) {
            ClassAdiantamento(*Database()).ConferirTotal(Cadastro().Chave(registro));
        }
    }
}

void FrameCadastroPedidoCompra::Gravar(void)
{
    revisado = false;
    FrameCadastroItensCompra::Gravar();
    if (revisado) {
        Recarregar(); // com o numero da revisao e a situacao
    }
}

void FrameCadastroPedidoCompra::AntesDeExcluir(const Json& registro)
{
    controle.ConferirExcluir(Cadastro().Chave(registro));
}

// ---- Os botoes

void FrameCadastroPedidoCompra::Grade(void)
{
    const Json tela = Formulario()->LerTela();
    const int item = Formulario()->ItemAtual(ITENS);
    FrameGradePedido janela(this, Database(), Cadastro(), tela, item < 0 ? wxString() : TextoDoJson(tela.at("itens").at(item).at(Caminho("/produto/id"))));
    if (janela.ShowModal() == wxID_OK && janela.Itens() != tela.at("itens")) {
        Formulario()->TrocarItens(ITENS, janela.Itens());
    }
}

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

void FrameCadastroPedidoCompra::Adiantamentos(void)
{
    Recarregar();
    FrameAdiantamentosPedido(this, Database(), Registro()).ShowModal();
}

// ---- Envio

void FrameCadastroPedidoCompra::Imprimir(void)
{
    const ClassDocumentoPedido documento(*Database(), Cadastro().Chave(Registro()));
    FrameImpressao(this, documento.Desenhar(), documento.Arquivo()).ShowModal();
}

bool FrameCadastroPedidoCompra::PodeEnviar(void)
{
    Recarregar(); // o que sai e o que esta no banco
    controle.ConferirEnvio(Registro());
    const std::vector<wxString> faltas = ClassControlePedido::Faltas(Registro());
    if (faltas.empty()) {
        return true;
    }
    wxString mensagem = "Confira antes de enviar:";
    for (const wxString& falta : faltas) {
        mensagem += "\n\n- " + falta;
    }
    return wxMessageBox(mensagem + "\n\nDeseja enviar assim mesmo?", "Enviar o pedido", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) == wxYES;
}

void FrameCadastroPedidoCompra::EnviarEmail(void)
{
    if (!PodeEnviar()) {
        return;
    }
    const ClassDocumentoPedido documento(*Database(), Cadastro().Chave(Registro()));
    const bool enviado = FrameEmail(this, documento.Email(), [&](wxWindow* janela, const ClassEmail::Mensagem& mensagem) {
        documento.Enviar(mensagem, [janela](const std::function<void(void)>& tarefa) { FrameEspera::Esperar(janela, "Enviando o e-mail...", tarefa); });
    }).ShowModal() == wxID_OK;
    if (enviado) {
        Recarregar();
        wxMessageBox("E-mail enviado.", "Enviar o pedido", wxOK | wxICON_INFORMATION, this);
    }
}

void FrameCadastroPedidoCompra::MarcarEnviado(void)
{
    if (!PodeEnviar() || wxMessageBox(TextoDoJson(Registro().at("situacao")) == "D" ? L"Use quando o fornecedor recebeu o pedido por outro meio, como o WhatsApp. Ele passa para Enviado, e o "
            L"PDF de agora fica no histórico.\n\nDeseja marcar como enviado?" : L"Use quando o fornecedor foi avisado por outro meio, como o WhatsApp. O PDF de agora fica no histórico.\n\n"
            L"Deseja marcar como enviado?", "Marcar como enviado", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) {
        return;
    }
    ClassDocumentoPedido(*Database(), Cadastro().Chave(Registro())).MarcarEnviado();
    Recarregar();
}

// ---- Depois do envio

void FrameCadastroPedidoCompra::Confirmacao(void)
{
    Recarregar();
    controle.ConferirConfirmar(Cadastro().Chave(Registro()));
    if (FrameConfirmacaoPedido(this, *Database(), Registro()).ShowModal() == wxID_OK) {
        Recarregar();
    }
}

void FrameCadastroPedidoCompra::Cancelar(void)
{
    Recarregar();
    controle.ConferirCancelar(Cadastro().Chave(Registro()));
    FrameCancelarPedido janela(this, *Database(), Registro());
    if (janela.ShowModal() == wxID_OK) {
        Recarregar();
        if (!janela.Adiantamento().empty()) {
            wxMessageBox(janela.Adiantamento(), "Cancelar o pedido", wxOK | wxICON_INFORMATION, this);
        }
    }
}

void FrameCadastroPedidoCompra::Reabrir(void)
{
    Recarregar();
    const bool inteiro = TextoDoJson(Registro().at("situacao")) == "C";
    if (wxMessageBox(inteiro ? L"O pedido volta para Enviado, e precisa ser enviado de novo ao fornecedor.\n\nDeseja reabrir?" :
            L"Os itens cancelados voltam a valer, e o pedido precisa ser enviado de novo ao fornecedor.\n\nDeseja reabrir?", "Reabrir o pedido",
            wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) == wxYES) {
        const wxString adiantamento = controle.Reabrir(Registro());
        Recarregar();
        if (!adiantamento.empty()) {
            wxMessageBox(adiantamento, "Reabrir o pedido", wxOK | wxICON_INFORMATION, this);
        }
    }
}

// ---- Recebimento

void FrameCadastroPedidoCompra::AbrirNaEntrada(const wxString& texto)
{
    wxCommandEvent abrir(wxEVT_MENU, ID_EntradaCompra);
    abrir.SetString(texto);
    GetParent()->GetEventHandler()->ProcessEvent(abrir);
}

void FrameCadastroPedidoCompra::GerarEntrada(void)
{
    Recarregar();
    const wxString id = Cadastro().Chave(Registro()), situacao = TextoDoJson(Registro().at("situacao"));
    if (situacao == "C") {
        throw ERPException(L"Este pedido está cancelado, e não recebe mercadoria. Para voltar a usar, clique em Mais > Reabrir.");
    }
    if (situacao == "R") {
        throw ERPException(L"Este pedido já foi todo recebido. As compras dele estão em Mais > Entradas.");
    }
    if (situacao == "D") {
        if (wxMessageBox(L"Este pedido ainda está em digitação, e só um pedido enviado recebe mercadoria.\n\nDeseja marcar como enviado e gerar a entrada? Depois disso, cada mudança nele vira uma "
                L"revisão.", "Gerar entrada", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES || !PodeEnviar()) {
            return;
        }
        ClassDocumentoPedido(*Database(), id).MarcarEnviado();
        Recarregar();
    }
    const std::vector<wxString> abertas = recebimento.Abertas(id);
    if (!abertas.empty()) {
        wxMessageDialog pergunta(this, wxString::Format(L"Este pedido já está na compra %s, que ainda não foi efetivada.\n\nDeseja abrir essa, ou gerar outra com o que não está nela?", abertas[0]),
            "Gerar entrada", wxYES_NO | wxCANCEL | wxICON_QUESTION);
        pergunta.SetYesNoCancelLabels("&Abrir essa", "&Gerar outra", "&Cancelar");
        const int resposta = pergunta.ShowModal();
        if (resposta == wxID_CANCEL) {
            return;
        }
        if (resposta == wxID_YES) {
            AbrirNaEntrada("compra=" + abertas[0]);
            return;
        }
    }
    AbrirNaEntrada("pedido=" + id);
}

void FrameCadastroPedidoCompra::Entradas(void)
{
    FrameEntradasPedido janela(this, Database(), Cadastro().Chave(Registro()));
    if (janela.ShowModal() == wxID_OK) {
        if (!ClassUsuario(*Database()).Pode("entrada_compra")) {
            throw ERPException(L"Seu usuário não tem acesso à entrada de compra.");
        }
        AbrirNaEntrada("compra=" + janela.Compra());
    }
}

void FrameCadastroPedidoCompra::MostrarMais(void)
{
    const Json& registro = Registro();
    const wxString situacao = TextoDoJson(registro.at("situacao"));
    const bool aberto = situacao == "E" || situacao == "P", pode = ClassUsuario(*Database()).Pode("cancelar_pedido");
    wxMenu menu;
    menu.Append(ID_MarcarEnviado, "Marcar como &enviado...")->Enable(situacao == "D" || !ClassControlePedido::Aviso(registro).empty());
    menu.Append(ID_Confirmacao, L"Con&firmação do fornecedor...")->Enable(aberto);
    menu.AppendSeparator();
    menu.Append(ID_Cancelar, "&Cancelar...")->Enable(aberto && pode);
    menu.Append(ID_Reabrir, "&Reabrir...")->Enable(pode && ClassControlePedido::PodeReabrir(registro));
    menu.AppendSeparator();
    menu.Append(ID_Adiantamentos, "&Adiantamento...")->Enable(situacao != "D");
    const int entradas = recebimento.QuantasEntradas(Cadastro().Chave(registro));
    menu.Append(ID_Entradas, entradas > 0 ? wxString::Format("En&tradas (%d)...", entradas) : wxString("En&tradas..."))->Enable(entradas > 0);
    menu.Append(ID_Historico, L"&Histórico...")->Enable(situacao != "D");
    switch (GetPopupMenuSelectionFromUser(menu, ScreenToClient(m_btnMais->ClientToScreen(wxPoint(0, m_btnMais->GetSize().y))))) {
    case ID_MarcarEnviado: MarcarEnviado(); break;
    case ID_Confirmacao: Confirmacao(); break;
    case ID_Cancelar: Cancelar(); break;
    case ID_Reabrir: Reabrir(); break;
    case ID_Adiantamentos: Adiantamentos(); break;
    case ID_Entradas: Entradas(); break;
    case ID_Historico: FrameHistoricoPedido(this, Database(), Cadastro().Chave(registro)).ShowModal(); break;
    }
}
