#include "FrameCadastroFormaPagamento.h"
#include "FramePesquisaFormaPagamento.h"
#include "Util.h"

FrameCadastroFormaPagamento::FrameCadastroFormaPagamento(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "forma_pagamento", database)
{
    SetSize(FromDIP(wxSize(680, 300)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroFormaPagamento::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaFormaPagamento>(this, Database());
}

void FrameCadastroFormaPagamento::AntesDeGravar(Json& registro)
{
    registro["nome"] = TextoDoJson(registro.at("nome")).Strip(wxString::both).utf8_string();
    Json& dias = registro["dias_credito"];
    if (dias.is_null()) {
        dias = 0;
    }
    if (dias.get<double>() < 0 || dias.get<double>() > 365) {
        throw CampoException(L"Os dias para o crédito precisam ser de 0 a 365.", "/dias_credito");
    }
}
