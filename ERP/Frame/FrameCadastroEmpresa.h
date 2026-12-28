#pragma once

#include "FrameCadastroPessoa.h"

// Empresas que emitem as notas: uma pessoa mais os campos da tabela empresa (ver "herda"
// em ClassEstrutura), com as abas Fiscal, Emissao de notas, que tem a
// NF-e, a NFC-e e o certificado digital, Envio de e-mail e Logotipo.
class FrameCadastroEmpresa : public FrameCadastroPessoa
{
public:
    FrameCadastroEmpresa(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AoMudarModo(void) override;
    void AntesDeGravar(Json& registro) override;

private:
    void ConferirRegime(const Json& registro) const;
    void ConferirListas(Json& registro) const; // percentuais do Simples e inscricoes de ST
    void ConferirCertificado(const Json& registro); // abre com a senha, se um dos dois mudou
    void ConferirEmail(Json& registro) const;
    void TestarSefaz(void);
    void TestarEmail(void);
};
