#include "FrameCadastroTransferenciaConta.h"
#include "FramePesquisaMovimento.h"

FrameCadastroTransferenciaConta::FrameCadastroTransferenciaConta(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastroMovimento(parent, "transferencia_conta", database)
{
    SetSize(FromDIP(wxSize(960, 420)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroTransferenciaConta::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaTransferenciaConta>(this, Database());
}

void FrameCadastroTransferenciaConta::AoLer(Json& registro)
{
    if (registro.at("tipo") != "T" || !Texto(registro, "/transferencia").empty()) {
        throw ERPException(L"Este registro não é a saída de uma transferência.");
    }
    registro["valor"] = (-Decimal::DoJson(registro.at("valor"))).Json();
}

void FrameCadastroTransferenciaConta::AntesDeEditar(const Json& registro)
{
    financeiro.ConferirLivre(Texto(registro, "/id"));
}

void FrameCadastroTransferenciaConta::AntesDeGravar(Json& registro)
{
    if (GetModo() == Modo::Edicao) {
        financeiro.ConferirLivre(Texto(registro, "/id")); // pode ter sido conciliada enquanto isso
    }
    AcertarTextos(registro);
    for (const char* campo : { "/data_pagto", "/valor", "/conta_corrente/id", "/conta_destino/id", "/empresa/id" }) {
        if (Texto(registro, campo).empty()) {
            return; // quem avisa e o campo requerido
        }
    }
    ConferirValor(registro);
    if (Texto(registro, "/conta_corrente/id") == Texto(registro, "/conta_destino/id")) {
        throw CampoException(L"A conta em que o dinheiro entra precisa ser diferente da conta de onde ele sai.", "/conta_destino");
    }
    for (const std::string campo : { "/conta_corrente", "/conta_destino" }) {
        const wxString conta = Texto(registro, (campo + "/id").c_str());
        if (Mudou(registro, (campo + "/id").c_str()) || Mudou(registro, "/empresa/id")) { // o que ja estava gravado continua
            financeiro.ConferirConta(conta, Texto(registro, "/empresa/id"), campo);
        }
        financeiro.ConferirPeriodo(conta, Texto(registro, "/data_pagto"), "/data_pagto");
    }
    ConfirmarDataFutura(registro);
    registro["valor"] = (-Decimal::DoJson(registro.at("valor"))).Json();
}

void FrameCadastroTransferenciaConta::AoGravar(const Json& registro)
{
    financeiro.AcertarLancamento(Texto(registro, "/id"));
    ConciliarComALinha(registro);
}

void FrameCadastroTransferenciaConta::AntesDeExcluir(const Json& registro)
{
    financeiro.ConferirLivre(Texto(registro, "/id"));
}

void FrameCadastroTransferenciaConta::AoExcluir(const Json& registro)
{
    financeiro.AcertarLancamento(Texto(registro, "/id"));
}
