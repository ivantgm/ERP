#pragma once

#include "FrameCadastro.h"

// Locais em que o estoque fica, cada um de uma empresa: lojas, depositos e o Full dos canais.
class FrameCadastroLocalEstoque : public FrameCadastro
{
public:
    FrameCadastroLocalEstoque(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AoIniciar(Json& registro) override;
    void AntesDeGravar(Json& registro) override;
    void AntesDeExcluir(const Json& registro) override;
};
