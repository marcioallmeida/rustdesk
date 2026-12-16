// Visual da marca para a janela principal. Copiado para
// flutter/lib/desktop/widgets/ pelo aplicar-marca.ps1.
// Depende apenas do Flutter, para poder ser conferido isoladamente.
import 'dart:typed_data';

import 'package:flutter/material.dart';

const kMtecBlue = Color(0xFF0A6FD8);
const kMtecBlueDark = Color(0xFF05479B);
const kMtecNavy = Color(0xFF0B1F3A);
const kMtecSky = Color(0xFF29B6F6);
const kMtecSymbolAsset = 'assets/marca_simbolo.png';
const kMtecTitleBarHeight = 58.0;
const kMtecLeftPaneWidth = 236.0;
const kMtecDisplayName = 'GestãoTI Remote';

bool mtecIsDark(BuildContext context) =>
    Theme.of(context).brightness == Brightness.dark;

Color mtecTextColor(BuildContext context) =>
    mtecIsDark(context) ? Colors.white : kMtecNavy;

Color mtecCardColor(BuildContext context) =>
    mtecIsDark(context) ? const Color(0xFF26282F) : Colors.white;

Color mtecBorderColor(BuildContext context) =>
    mtecIsDark(context) ? const Color(0xFF3A3D46) : const Color(0xFFE1E7F0);

Color mtecPaneColor(BuildContext context) => mtecIsDark(context)
    ? Theme.of(context).colorScheme.background
    : const Color(0xFFF4F6FA);

Widget mtecSymbol({double? height}) => Image.asset(
      kMtecSymbolAsset,
      height: height,
      fit: BoxFit.contain,
      filterQuality: FilterQuality.medium,
      errorBuilder: (context, error, stackTrace) => const SizedBox.shrink(),
    );

/// Simbolo, divisor e o nome do programa em duas cores (barra de titulo).
class MtecBrand extends StatelessWidget {
  const MtecBrand({Key? key, required this.name}) : super(key: key);

  final String name;

  @override
  Widget build(BuildContext context) {
    // "GestãoTI Remote" vira "GestãoTI " + "Remote": corta na ultima maiuscula.
    final capitals = RegExp(r'[A-Z]').allMatches(name).toList();
    final cut = capitals.isEmpty || capitals.last.start == 0
        ? name.length
        : capitals.last.start;
    return Row(
      mainAxisSize: MainAxisSize.min,
      children: [
        mtecSymbol(height: 42),
        Container(
          width: 1,
          height: 30,
          margin: const EdgeInsets.symmetric(horizontal: 12),
          color: mtecBorderColor(context),
        ),
        Text.rich(
          TextSpan(
            children: [
              TextSpan(
                text: name.substring(0, cut),
                style: TextStyle(color: mtecTextColor(context)),
              ),
              TextSpan(
                text: name.substring(cut),
                style: const TextStyle(color: kMtecBlue),
              ),
            ],
          ),
          style: const TextStyle(
            fontSize: 23,
            fontWeight: FontWeight.w800,
            fontStyle: FontStyle.italic,
          ),
        ),
      ],
    );
  }
}

/// Nome e logo do cliente atendido, enviados pelo painel.
class MtecClientCard extends StatelessWidget {
  const MtecClientCard({Key? key, required this.name, this.logo})
      : super(key: key);

  final String name;
  final Uint8List? logo;

  @override
  Widget build(BuildContext context) {
    return Container(
      width: double.infinity,
      margin: const EdgeInsets.fromLTRB(12, 8, 12, 0),
      padding: const EdgeInsets.all(10),
      decoration: BoxDecoration(
        // Fundo claro sempre: logos costumam ser feitos para fundo branco.
        color: Colors.white,
        borderRadius: BorderRadius.circular(10),
        border: Border.all(color: mtecBorderColor(context)),
      ),
      child: Column(
        children: [
          if (logo != null)
            Image.memory(
              logo!,
              height: 44,
              fit: BoxFit.contain,
              gaplessPlayback: true,
              errorBuilder: (context, error, stackTrace) =>
                  const SizedBox.shrink(),
            ),
          if (logo != null) const SizedBox(height: 6),
          Text(
            name,
            textAlign: TextAlign.center,
            style: const TextStyle(
                color: kMtecNavy, fontSize: 12, fontWeight: FontWeight.w600),
          ),
        ],
      ),
    );
  }
}

/// Titulo de secao com icone azul.
class MtecSectionTitle extends StatelessWidget {
  const MtecSectionTitle({Key? key, required this.icon, required this.text})
      : super(key: key);

  final IconData icon;
  final String text;

  @override
  Widget build(BuildContext context) {
    return Row(
      children: [
        Icon(icon, color: kMtecBlue, size: 22),
        const SizedBox(width: 8),
        Expanded(
          child: Text(
            text,
            overflow: TextOverflow.ellipsis,
            style: TextStyle(
              fontSize: 17,
              fontWeight: FontWeight.w700,
              color: mtecTextColor(context),
            ),
          ),
        ),
      ],
    );
  }
}

/// Cartao branco com barra azul a esquerda (ID e senha).
class MtecInfoCard extends StatelessWidget {
  const MtecInfoCard({
    Key? key,
    required this.icon,
    required this.label,
    required this.child,
    this.trailing,
  }) : super(key: key);

  final IconData icon;
  final String label;
  final Widget child;
  final Widget? trailing;

  @override
  Widget build(BuildContext context) {
    final faded = mtecTextColor(context).withOpacity(0.6);
    return Container(
      margin: const EdgeInsets.fromLTRB(12, 5, 12, 5),
      decoration: BoxDecoration(
        borderRadius: BorderRadius.circular(10),
        border: Border.all(color: mtecBorderColor(context)),
      ),
      child: ClipRRect(
        borderRadius: BorderRadius.circular(9),
        child: Container(
          padding: const EdgeInsets.fromLTRB(10, 7, 8, 5),
          decoration: BoxDecoration(
            color: mtecCardColor(context),
            border: const Border(
              left: BorderSide(color: kMtecBlue, width: 4),
            ),
          ),
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Row(
                children: [
                  Icon(icon, size: 16, color: faded),
                  const SizedBox(width: 6),
                  Expanded(
                    child: Text(
                      label,
                      maxLines: 1,
                      overflow: TextOverflow.ellipsis,
                      style: TextStyle(fontSize: 12, color: faded),
                    ),
                  ),
                  if (trailing != null) trailing!,
                ],
              ),
              child,
            ],
          ),
        ),
      ),
    );
  }
}

/// Botao pequeno com borda (copiar, atualizar, editar).
class MtecIconAction extends StatelessWidget {
  const MtecIconAction({
    Key? key,
    required this.icon,
    required this.tooltip,
    required this.onTap,
  }) : super(key: key);

  final IconData icon;
  final String tooltip;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    return Padding(
      padding: const EdgeInsets.only(left: 4),
      child: Tooltip(
        message: tooltip,
        child: InkWell(
          borderRadius: BorderRadius.circular(7),
          onTap: onTap,
          child: Container(
            width: 26,
            height: 26,
            decoration: BoxDecoration(
              borderRadius: BorderRadius.circular(7),
              border: Border.all(color: mtecBorderColor(context)),
            ),
            child: Icon(
              icon,
              size: 15,
              color: mtecTextColor(context).withOpacity(0.7),
            ),
          ),
        ),
      ),
    );
  }
}

/// Cartao azul de aviso (instalar, atualizar, permissoes).
class MtecHelpCard extends StatelessWidget {
  const MtecHelpCard({
    Key? key,
    required this.title,
    required this.content,
    required this.buttonText,
    required this.buttonIcon,
    required this.onPressed,
    this.helpText,
    this.onHelp,
  }) : super(key: key);

  final String title;
  final String content;
  final String buttonText;
  final IconData? buttonIcon;
  final VoidCallback onPressed;
  final String? helpText;
  final VoidCallback? onHelp;

  @override
  Widget build(BuildContext context) {
    return Container(
      width: double.infinity,
      padding: const EdgeInsets.all(14),
      decoration: BoxDecoration(
        borderRadius: BorderRadius.circular(14),
        gradient: const LinearGradient(
          begin: Alignment.topLeft,
          end: Alignment.bottomRight,
          colors: [kMtecBlueDark, kMtecBlue, kMtecSky],
          stops: [0.0, 0.7, 1.0],
        ),
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          if (title.isNotEmpty)
            Padding(
              padding: const EdgeInsets.only(bottom: 8),
              child: Text(
                title,
                style: const TextStyle(
                  color: Colors.white,
                  fontWeight: FontWeight.bold,
                  fontSize: 14,
                ),
              ),
            ),
          if (content.isNotEmpty)
            Row(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                const Icon(Icons.info_outline, color: Colors.white, size: 20),
                const SizedBox(width: 8),
                Expanded(
                  child: Text(
                    content,
                    style: const TextStyle(
                      color: Colors.white,
                      fontSize: 12,
                      height: 1.45,
                    ),
                  ),
                ),
              ],
            ),
          if (buttonText.isNotEmpty)
            Padding(
              padding: const EdgeInsets.only(top: 12),
              child: SizedBox(
                width: double.infinity,
                height: 36,
                child: OutlinedButton(
                  onPressed: onPressed,
                  // no modo claro o tema pinta o fundo do botao de cinza claro:
                  // o texto branco sumia, entao ali o botao e branco com texto azul
                  style: OutlinedButton.styleFrom(
                    backgroundColor: mtecIsDark(context) ? null : Colors.white,
                    foregroundColor:
                        mtecIsDark(context) ? Colors.white : kMtecBlueDark,
                    side: const BorderSide(color: Colors.white, width: 1.3),
                    shape: RoundedRectangleBorder(
                      borderRadius: BorderRadius.circular(9),
                    ),
                  ),
                  child: Row(
                    mainAxisAlignment: MainAxisAlignment.center,
                    children: [
                      if (buttonIcon != null) ...[
                        Icon(buttonIcon, size: 18),
                        const SizedBox(width: 8),
                      ],
                      Flexible(
                        child: Text(
                          buttonText,
                          overflow: TextOverflow.ellipsis,
                          style: const TextStyle(
                            fontSize: 15,
                            fontWeight: FontWeight.w600,
                          ),
                        ),
                      ),
                    ],
                  ),
                ),
              ),
            ),
          if (helpText != null)
            Center(
              child: Padding(
                padding: const EdgeInsets.only(top: 8),
                child: InkWell(
                  onTap: onHelp,
                  child: Text(
                    helpText!,
                    style: const TextStyle(
                      color: Colors.white,
                      fontSize: 12,
                      decoration: TextDecoration.underline,
                    ),
                  ),
                ),
              ),
            ),
        ],
      ),
    );
  }
}

/// Cartao principal "Controle um computador remoto", com o simbolo ao lado
/// quando houver largura.
class MtecHeroCard extends StatelessWidget {
  const MtecHeroCard({Key? key, required this.child}) : super(key: key);

  final Widget child;

  @override
  Widget build(BuildContext context) {
    final dark = mtecIsDark(context);
    return Container(
      width: double.infinity,
      margin: const EdgeInsets.only(right: 12),
      decoration: BoxDecoration(
        borderRadius: BorderRadius.circular(14),
        border: Border.all(color: mtecBorderColor(context)),
        gradient: LinearGradient(
          begin: Alignment.centerLeft,
          end: Alignment.centerRight,
          colors: dark
              ? const [Color(0xFF26282F), Color(0xFF1F2D45)]
              : const [Colors.white, Color(0xFFE6F2FD)],
        ),
      ),
      child: ClipRRect(
        borderRadius: BorderRadius.circular(13),
        child: Stack(
          children: [
            const Positioned.fill(
              child: CustomPaint(painter: MtecWavePainter()),
            ),
            Padding(
              padding: const EdgeInsets.fromLTRB(20, 20, 20, 18),
              child: LayoutBuilder(
                builder: (context, constraints) {
                  // 450 deixa o simbolo aparecer na janela de 800 de largura;
                  // 332 e o minimo para o titulo caber sem reticencias.
                  if (constraints.maxWidth < 450) {
                    return child;
                  }
                  return Row(
                    children: [
                      SizedBox(width: 332, child: child),
                      const SizedBox(width: 12),
                      Expanded(child: Center(child: mtecSymbol(height: 120))),
                    ],
                  );
                },
              ),
            ),
          ],
        ),
      ),
    );
  }
}

/// Ondas azuis no canto inferior direito do cartao principal.
class MtecWavePainter extends CustomPainter {
  const MtecWavePainter();

  @override
  void paint(Canvas canvas, Size size) {
    final w = size.width;
    final h = size.height;
    final far = Path()
      ..moveTo(w * 0.52, h)
      ..quadraticBezierTo(w * 0.80, h * 0.80, w, h * 0.18)
      ..lineTo(w, h)
      ..close();
    canvas.drawPath(far, Paint()..color = kMtecSky.withOpacity(0.12));
    final near = Path()
      ..moveTo(w * 0.68, h)
      ..quadraticBezierTo(w * 0.90, h * 0.90, w, h * 0.55)
      ..lineTo(w, h)
      ..close();
    canvas.drawPath(near, Paint()..color = kMtecBlue.withOpacity(0.14));
  }

  @override
  bool shouldRepaint(covariant CustomPainter oldDelegate) => false;
}

/// Faixa curva da barra de titulo.
class MtecSwooshPainter extends CustomPainter {
  const MtecSwooshPainter();

  @override
  void paint(Canvas canvas, Size size) {
    // Deixa livre a area dos botoes da janela, a direita.
    final end = size.width - 150;
    final start = size.width * 0.46;
    if (end - start < 80) return;
    final span = end - start;
    final h = size.height;
    final rect = Rect.fromLTWH(start, 0, span, h);

    final band = Path()
      ..moveTo(start, h)
      ..quadraticBezierTo(start + span * 0.62, h * 0.82, end - span * 0.14, 0)
      ..lineTo(end, 0)
      ..quadraticBezierTo(start + span * 0.70, h * 0.98, start, h)
      ..close();
    canvas.drawPath(
      band,
      Paint()
        ..shader = const LinearGradient(
          colors: [Color(0x0029B6F6), kMtecSky, kMtecBlueDark],
        ).createShader(rect),
    );

    final line = Path()
      ..moveTo(start + span * 0.12, h)
      ..quadraticBezierTo(start + span * 0.66, h * 0.86, end - span * 0.24, 0);
    canvas.drawPath(
      line,
      Paint()
        ..style = PaintingStyle.stroke
        ..strokeWidth = 2
        ..color = kMtecBlue.withOpacity(0.35),
    );
  }

  @override
  bool shouldRepaint(covariant CustomPainter oldDelegate) => false;
}
