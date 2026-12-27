#pragma once

#include "FrameCadastro.h"

// Marcas dos produtos.
class FrameCadastroMarca : public FrameCadastro
{
public:
    FrameCadastroMarca(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AntesDeGravar(Json& registro) override;
};
