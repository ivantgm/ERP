#pragma once

#include "ClassFinanceiro.h"
#include "FrameCadastro.h"

// Base dos cadastros da tabela movimento_financeiro: as contas a pagar e a receber, os lancamentos
// avulsos e as transferencias. Tem as conferencias que sao iguais neles.
class FrameCadastroMovimento : public FrameCadastro
{
protected:
    FrameCadastroMovimento(wxWindow* parent, const wxString& layout, std::shared_ptr<ClassDatabase> database);

    void AoIniciar(Json& registro) override;

    ClassFinanceiro financeiro;

    static wxString Texto(const Json& registro, const char* campo); // sem os espacos das pontas
    bool Mudou(const Json& registro, const char* campo) const; // sempre, em um registro novo
    static void AcertarTextos(Json& registro);
    // Lancam CampoException.
    static void ConferirValor(const Json& registro);
    void ConferirClassificacao(const Json& registro) const; // a conta corrente e o plano de contas
    void ConferirRateio(const Json& registro) const;
    // Lanca AcaoCanceladaException se a pessoa desistir.
    void ConfirmarDataFutura(const Json& registro);
};
