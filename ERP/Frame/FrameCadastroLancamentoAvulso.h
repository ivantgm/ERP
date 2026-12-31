#pragma once

#include "FrameCadastroMovimento.h"

// Dinheiro que entrou ou saiu de uma conta corrente sem ser de uma conta a pagar ou a receber: o tipo A
// da movimento_financeiro. A operacao, Entrada ou Saida, so existe na tela: no banco, a saida e negativa.
class FrameCadastroLancamentoAvulso : public FrameCadastroMovimento
{
public:
    FrameCadastroLancamentoAvulso(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AoLer(Json& registro) override;
    void AntesDeEditar(const Json& registro) override;
    void AntesDeGravar(Json& registro) override;
    void AoGravar(const Json& registro) override;
    void AntesDeExcluir(const Json& registro) override;
};
