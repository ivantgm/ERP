#pragma once

#include "ClassFinanceiro.h"
#include "FrameCadastro.h"

// Contas em bancos, caixas e contas transitorias, com as empresas que podem usar cada uma. O saldo
// nunca e gravado: e a soma dos lancamentos. O saldo inicial da tela tambem e um deles, do tipo I.
class FrameCadastroContaCorrente : public FrameCadastro
{
public:
    FrameCadastroContaCorrente(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AoLer(Json& registro) override;
    void AntesDeGravar(Json& registro) override;
    void AoGravar(const Json& registro) override;
    void AntesDeRestaurar(const Json& registro) override;

private:
    ClassFinanceiro financeiro;
    ClassFinanceiro::SaldoInicial saldo; // da tela, para AoGravar()

    void LerSaldoDaTela(const Json& registro); // lanca CampoException
    // Na conta em banco, o banco e a conta precisam estar preenchidos e nao podem ser os de outra.
    void ConferirBanco(const Json& registro);
};
