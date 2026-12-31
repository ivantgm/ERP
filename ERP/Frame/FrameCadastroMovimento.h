#pragma once

#include "ClassConciliacao.h"
#include "FrameCadastro.h"
#include <optional>

// Base dos cadastros da tabela movimento_financeiro: as contas a pagar e a receber, os lancamentos
// avulsos e as transferencias. Tem as conferencias que sao iguais neles.
class FrameCadastroMovimento : public FrameCadastro
{
public:
    // O registro novo ja vem com o que esta nesta linha do extrato do banco e, ao gravar, fica conciliado
    // com ela. Serve ao lancamento avulso e a transferencia.
    void SetLinhaDoBanco(const ClassConciliacao::Linha& linha) { linha_banco = linha; }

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
    void ConciliarComALinha(const Json& registro); // se houver uma. Chame no AoGravar()
    // Lanca AcaoCanceladaException se a pessoa desistir.
    void ConfirmarDataFutura(const Json& registro);

private:
    std::optional<ClassConciliacao::Linha> linha_banco;
};
