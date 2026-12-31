#pragma once

#include "FrameCadastroMovimento.h"

// Dinheiro que passa de uma conta corrente para outra: o tipo T da movimento_financeiro. O registro da
// tela e a saida, e a ClassFinanceiro mantem a entrada igual a ela.
class FrameCadastroTransferenciaConta : public FrameCadastroMovimento
{
public:
    FrameCadastroTransferenciaConta(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AoLer(Json& registro) override;
    void AntesDeEditar(const Json& registro) override;
    void AntesDeGravar(Json& registro) override;
    void AoGravar(const Json& registro) override;
    void AntesDeExcluir(const Json& registro) override;
    void AoExcluir(const Json& registro) override;
};
