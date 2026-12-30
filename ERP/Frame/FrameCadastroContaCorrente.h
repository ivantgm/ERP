#pragma once

#include "FrameCadastro.h"

// Contas em bancos, caixas e contas transitorias, com as empresas que podem usar cada uma. O saldo
// nunca e gravado: vai ser a soma dos lancamentos.
class FrameCadastroContaCorrente : public FrameCadastro
{
public:
    FrameCadastroContaCorrente(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AntesDeGravar(Json& registro) override;
    void AntesDeRestaurar(const Json& registro) override;

private:
    // Na conta em banco, o banco e a conta precisam estar preenchidos e nao podem ser os de outra.
    void ConferirBanco(const Json& registro);
};
