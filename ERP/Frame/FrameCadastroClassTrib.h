#pragma once

#include "FrameCadastro.h"

// Classificacao do IBS e da CBS (cClassTrib), com a tabela oficial ja incluida (ver DadosFiscais.h).
class FrameCadastroClassTrib : public FrameCadastro
{
public:
    FrameCadastroClassTrib(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AntesDeGravar(Json& registro) override;
};
