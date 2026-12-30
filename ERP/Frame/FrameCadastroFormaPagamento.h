#pragma once

#include "FrameCadastro.h"

// Formas de pagamento, com o codigo da NF-e e a conta em que o dinheiro costuma cair.
class FrameCadastroFormaPagamento : public FrameCadastro
{
public:
    FrameCadastroFormaPagamento(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AntesDeGravar(Json& registro) override;
};
