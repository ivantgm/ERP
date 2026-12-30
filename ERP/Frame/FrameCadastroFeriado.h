#pragma once

#include "FrameCadastro.h"

// Dias em que os bancos nao abrem.
class FrameCadastroFeriado : public FrameCadastro
{
public:
    FrameCadastroFeriado(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AntesDeGravar(Json& registro) override;
};
