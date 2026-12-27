#pragma once

#include "FrameCadastro.h"

// PIS e Cofins dos produtos que nao pagam a aliquota basica: monofasicos, de aliquota zero e
// outros, com as tabelas do Sped Contribuicoes ja incluidas (ver DadosImpostos.h).
class FrameCadastroPisCofins : public FrameCadastro
{
public:
    FrameCadastroPisCofins(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AntesDeGravar(Json& registro) override;
    void AntesDeRestaurar(const Json& registro) override;

private:
    // Outro registro igual no mesmo periodo deixaria duvida sobre qual vale.
    void ConferirPeriodo(const Json& registro);
};
