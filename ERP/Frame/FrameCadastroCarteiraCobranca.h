#pragma once

#include "FrameCadastro.h"

// Carteiras de cobranca. As que nao compoem o caixa ficam fora do saldo das contas.
class FrameCadastroCarteiraCobranca : public FrameCadastro
{
public:
    FrameCadastroCarteiraCobranca(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AntesDeGravar(Json& registro) override;
};
