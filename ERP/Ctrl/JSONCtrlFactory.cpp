#include "JSONCtrlFactory.h"
#include "CheckBoxCtrl.h"
#include "ChoiceCtrl.h"
#include "ClassMascara.h"
#include "ComboBoxCtrl.h"
#include "ComboFlags.h"
#include "CpfCnpjCtrl.h"
#include "DateTextCtrl.h"
#include "DoubleCtrl.h"
#include "FileCtrl.h"
#include "ImageCtrl.h"
#include "IntegerCtrl.h"
#include "Lookup.h"
#include "MemoCtrl.h"
#include "PasswordCtrl.h"
#include "Util.h"

using Json = JSONCtrl::Json;

JSONCtrl* JSONCtrlFactory::Criar(wxWindow* parent, const JSONCtrl::Campo& campo, const Json& valor)
{
    const Json& no = *campo.no;
    const wxString tipo = TextoDoAtributo(no, "tipo");
    if (tipo == "arquivo") {
        return new FileCtrl(parent, campo, valor);
    }
    if (tipo == "imagem") {
        return new ImageCtrl(parent, campo, valor);
    }
    if (tipo == "lista_aberta") {
        return new ComboBoxCtrl(parent, campo, valor);
    }
    if (tipo == "lista_fechada") {
        return new ChoiceCtrl(parent, campo, valor);
    }
    if (tipo == "data") {
        return new DateTextCtrl(parent, campo, valor);
    }
    if (tipo == "senha") {
        return new PasswordCtrl(parent, campo, valor);
    }
    uint32_t bits = 0;
    if (tipo == "flags" && ComboFlags::LerBits(valor, bits)) {
        return new ComboFlags(parent, campo, valor);
    }
    if ((tipo.empty() || tipo == "flags" ? valor.is_boolean() : tipo == "sim_nao") && CheckBoxCtrl::Aceita(valor)) {
        return new CheckBoxCtrl(parent, campo, valor);
    }
    if (tipo == "inteiro") {
        return new IntegerCtrl(parent, campo, valor);
    }
    if (tipo == "decimal") {
        return new DoubleCtrl(parent, campo, valor);
    }
    if (valor.is_number()) {
        return new NumberCtrl(parent, campo, valor);
    }
    if (tipo == "cpf-cnpj") {
        return new CpfCnpjCtrl(parent, campo, valor);
    }
    if (TamanhoDoAtributo(no, "linhas") > 1 || TextoDoJson(valor).Contains("\n")) {
        return new MemoCtrl(parent, campo, valor);
    }
    return new TextCtrl(parent, campo, valor);
}

wxString JSONCtrlFactory::TextoDaCelula(const Json& valor, const Json& no)
{
    if (valor.is_object() && TextoDoAtributo(Atributo(no, "banco"), "gravar") == "lookup") {
        return Lookup::TextoDaCelula(valor, no);
    }
    const wxString tipo = TextoDoAtributo(no, "tipo");
    if (!valor.is_number() && ClassMascara(no).Existe()) {
        return ClassMascara(no).Mostrar(TextoDoJson(valor));
    }
    if (tipo == "senha") {
        return PasswordCtrl::TextoDaCelula(valor);
    }
    if (tipo == "arquivo" || tipo == "imagem") {
        return FileCtrl::TextoDoArquivo(valor, "Arquivo gravado");
    }
    if (tipo == "data") {
        return DateTextCtrl::TextoDaCelula(valor);
    }
    if (tipo == "inteiro" || tipo == "decimal") {
        return NumberCtrl::TextoDoNumero(valor, no);
    }
    if (tipo == "lista_aberta" || tipo == "lista_fechada") {
        return JSONCtrl::CaptionDaOpcao(valor, no);
    }
    if (tipo == "flags") {
        return ComboFlags::TextoDaCelula(valor, no);
    }
    wxString texto = TextoDoJson(valor); // de varias linhas, aparece em uma so, para nao ficar cortado
    texto.Replace("\r\n", " ");
    texto.Replace("\n", " ");
    return texto;
}

bool JSONCtrlFactory::ColunaNumerica(const Json& no, bool so_numeros)
{
    const wxString tipo = TextoDoAtributo(no, "tipo");
    const bool com_opcoes = tipo == "lista_aberta" || tipo == "lista_fechada" || tipo == "flags"; // mostra o caption
    return (so_numeros && !com_opcoes) || tipo == "inteiro" || tipo == "decimal";
}

wxString JSONCtrlFactory::TextoDaSoma(const Json& itens, const std::string& campo, const Json& no)
{
    return NumberCtrl::TextoDaSoma(itens, campo, no);
}

std::vector<wxString> JSONCtrlFactory::TextosAcumulados(const Json& itens, const std::vector<int>& ordem, const std::string& campo,
    const Json& no)
{
    return NumberCtrl::TextosAcumulados(itens, ordem, campo, no);
}

int JSONCtrlFactory::Comparar(const Json& a, const Json& b, const Json& no)
{
    const wxString tipo = TextoDoAtributo(no, "tipo");
    const wxString texto_a = TextoDoJson(a), texto_b = TextoDoJson(b);
    if (tipo == "inteiro" || tipo == "decimal" || (a.is_number() && b.is_number())) {
        TextoNumero numero_a, numero_b;
        double valor_a = 0, valor_b = 0;
        if (LerTextoNumero(texto_a, numero_a) && LerTextoNumero(texto_b, numero_b) &&
            numero_a.Texto(".").ToCDouble(&valor_a) && numero_b.Texto(".").ToCDouble(&valor_b)) {
            return valor_a < valor_b ? -1 : valor_a > valor_b ? 1 : 0;
        }
        return texto_a.Cmp(texto_b); // um deles esta vazio
    }
    if (tipo == "data") {
        const auto iso = [](const wxString& texto) {
            const wxDateTime data = DateTextCtrl::DataDoJson(texto);
            return data.IsValid() ? data.FormatISODate() + texto.Mid(10) : texto;
        };
        return iso(texto_a).Cmp(iso(texto_b));
    }
    return SemAcentos(TextoDaCelula(a, no)).Cmp(SemAcentos(TextoDaCelula(b, no)));
}

Json JSONCtrlFactory::ValorVazio(const Json& no, const Json& modelo)
{
    const wxString tipo = TextoDoAtributo(no, "tipo");
    if (tipo == "objeto") {
        Json objeto = Json::object();
        for (const auto& campo : Atributo(no, "campos").items()) {
            objeto[campo.key()] = ValorVazio(campo.value(), Atributo(modelo, campo.key().c_str()));
        }
        return objeto;
    }
    if (tipo == "lista") {
        return Json::array();
    }
    if (tipo == "sim_nao") {
        return CheckBoxCtrl::ValorVazio(modelo);
    }
    return tipo == "texto" || tipo == "cpf-cnpj" || tipo == "senha" || tipo == "arquivo" || tipo == "imagem" ? Json("") : Json();
}
