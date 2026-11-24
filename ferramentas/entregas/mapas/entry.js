// Empacotado pelo esbuild (gera.sh): exportação de cenas do Excalidraw para SVG e conversão do esqueleto em cena completa.
import { exportToSvg, convertToExcalidrawElements } from "@excalidraw/excalidraw";
window.renderScene = async (skeleton) => {
  const elements = convertToExcalidrawElements(skeleton, { regenerateIds: false });
  const svg = await exportToSvg({
    elements,
    appState: { exportBackground: true, viewBackgroundColor: "#ffffff", exportWithDarkMode: false },
    files: null,
    exportPadding: 24,
  });
  return svg.outerHTML;
};
window.pronto = true;
window.toFull = (s) => convertToExcalidrawElements(s, { regenerateIds: false });
