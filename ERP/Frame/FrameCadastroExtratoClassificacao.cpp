#include "FrameCadastroExtratoClassificacao.h"
#include "ClassFinanceiro.h"
#include "FramePesquisaExtratoClassificacao.h"
#include "Util.h"

FrameCadastroExtratoClassificacao::FrameCadastroExtratoClassificacao(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "extrato_classificacao", database)
{
    SetSize(FromDIP(wxSize(760, 340)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroExtratoClassificacao::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaExtratoClassificacao>(this, Database());
}

void FrameCadastroExtratoClassificacao::AntesDeGravar(Json& registro)
{
    const wxString texto = TextoDoJson(registro.at("texto")).Strip(wxString::both);
    registro["texto"] = texto.utf8_string();
    if (!texto.empty() && texto.length() < 3) {
        throw CampoException(L"Use pelo menos 3 letras, para a regra não servir a quase tudo.", "/texto");
    }
    if (registro.at("ignorar") == true) {
        for (const char* campo : { "plano_contas", "centro_custo", "forma_pagamento" }) {
            if (!registro.at(campo).at("id").is_null()) {
                throw CampoException(L"A linha ignorada não vira um lançamento. Deixe este campo vazio, ou desmarque Ignorar.", std::string("/") + campo);
            }
        }
        return;
    }
    const wxString plano = TextoDoJson(registro.at("plano_contas").at("id"));
    if (plano.empty()) {
        throw CampoException(L"Escolha o plano de contas dos lançamentos desta regra, ou marque Ignorar.", "/plano_contas");
    }
    ClassFinanceiro(*Database()).ConferirPlano(plano, "/plano_contas");
}
