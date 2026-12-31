#include "FrameCadastroLancamentoAvulso.h"
#include "FramePesquisaMovimento.h"

FrameCadastroLancamentoAvulso::FrameCadastroLancamentoAvulso(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastroMovimento(parent, "lancamento_avulso", database)
{
    SetSize(FromDIP(wxSize(960, 620)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroLancamentoAvulso::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaLancamentoAvulso>(this, Database());
}

void FrameCadastroLancamentoAvulso::AoLer(Json& registro)
{
    if (registro.at("tipo") != "A") { // a tabela tem outros
        throw ERPException(L"Este registro não é um lançamento avulso.");
    }
    const Decimal valor = Decimal::DoJson(registro.at("valor"));
    registro["operacao"] = valor.Sinal() < 0 ? "S" : "E";
    registro["valor"] = (valor.Sinal() < 0 ? -valor : valor).Json();
}

void FrameCadastroLancamentoAvulso::AntesDeEditar(const Json& registro)
{
    financeiro.ConferirNaoConciliado(Texto(registro, "/id"));
}

void FrameCadastroLancamentoAvulso::AntesDeGravar(Json& registro)
{
    if (GetModo() == Modo::Edicao) {
        financeiro.ConferirNaoConciliado(Texto(registro, "/id")); // pode ter sido conciliado enquanto isso
    }
    AcertarTextos(registro);
    for (const char* campo : { "/data_pagto", "/valor", "/conta_corrente/id", "/empresa/id" }) {
        if (Texto(registro, campo).empty()) {
            return; // quem avisa e o campo requerido
        }
    }
    ConferirValor(registro);
    ConferirClassificacao(registro);
    ConferirRateio(registro);
    financeiro.ConferirInicio(Texto(registro, "/conta_corrente/id"), Texto(registro, "/data_pagto"), "/data_pagto");
    ConfirmarDataFutura(registro);
    if (Texto(registro, "/operacao") == "S") {
        registro["valor"] = (-Decimal::DoJson(registro.at("valor"))).Json();
    }
}

void FrameCadastroLancamentoAvulso::AoGravar(const Json& registro)
{
    financeiro.AcertarLancamento(Texto(registro, "/id"));
}

void FrameCadastroLancamentoAvulso::AntesDeExcluir(const Json& registro)
{
    financeiro.ConferirNaoConciliado(Texto(registro, "/id"));
}
