#include "FrameCadastroCondicaoPagamento.h"
#include "FrameMontarParcelas.h"
#include "FramePesquisaCondicaoPagamento.h"
#include "FrameTestarParcelas.h"
#include "Util.h"

static const FrameCadastroCondicaoPagamento::Json::json_pointer PARCELAS("/parcelas");

FrameCadastroCondicaoPagamento::FrameCadastroCondicaoPagamento(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "condicao_pagamento", database)
{
    AdicionarBotao("Test&ar", wxART_EXECUTABLE_FILE, [this] { Testar(); });
    SetSize(FromDIP(wxSize(860, 480)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroCondicaoPagamento::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaCondicaoPagamento>(this, Database());
}

// O botao de cima so vale na consulta, e os da tabela, na edicao.
void FrameCadastroCondicaoPagamento::AoMudarModo(void)
{
    Formulario()->AdicionarBotao(PARCELAS, "&Montar parcelas", wxART_LIST_VIEW, [this] { Montar(); });
    Formulario()->AdicionarBotao(PARCELAS, "Testar &parcelas", wxART_EXECUTABLE_FILE, [this] { Testar(); });
}

void FrameCadastroCondicaoPagamento::Testar(void)
{
    const ClassParcelas::Condicao condicao = ClassParcelas::DoRegistro(Formulario()->LerTela());
    ClassParcelas::Conferir(condicao);
    FrameTestarParcelas(this, condicao).ShowModal();
}

void FrameCadastroCondicaoPagamento::Montar(void)
{
    FrameMontarParcelas janela(this);
    if (janela.ShowModal() != wxID_OK) {
        return;
    }
    if (!Formulario()->LerTela().at(PARCELAS).empty() && wxMessageBox(L"Deseja trocar as parcelas que já estão na lista?", L"Confirmação",
            wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) {
        return;
    }
    Json parcelas = Json::array();
    for (int i = 0; i < janela.Quantidade(); i++) {
        Json item = Cadastro().NovoItem(PARCELAS);
        item["posicao"] = i + 1;
        item["dias"] = i == 0 && janela.Entrada() ? 0 : janela.Dias();
        parcelas.push_back(item);
    }
    Formulario()->TrocarItens(PARCELAS, parcelas);
}

void FrameCadastroCondicaoPagamento::AntesDeGravar(Json& registro)
{
    registro["nome"] = TextoDoJson(registro.at("nome")).Strip(wxString::both).utf8_string();
    ClassParcelas::Conferir(ClassParcelas::DoRegistro(registro));
}
