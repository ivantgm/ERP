#pragma once

#include "FrameCadastro.h"

// Centros de custo do financeiro.
class FrameCadastroCentroCusto : public FrameCadastro
{
public:
    FrameCadastroCentroCusto(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AntesDeGravar(Json& registro) override;
};
