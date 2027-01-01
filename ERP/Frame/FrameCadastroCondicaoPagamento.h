#pragma once

#include "ClassParcelas.h"
#include "FrameCadastro.h"

// Condicoes de pagamento, que geram as parcelas (ver ClassParcelas). O Testar mostra as parcelas de um valor, tambem com
// o que ainda nao foi gravado, e nao grava nada.
class FrameCadastroCondicaoPagamento : public FrameCadastro
{
public:
    FrameCadastroCondicaoPagamento(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AoMudarModo(void) override;
    void AntesDeGravar(Json& registro) override;

private:
    void Testar(void);
    void Montar(void); // varias parcelas de uma vez
};
