import { defineConfig, type Plugin } from "vite";
import react from "@vitejs/plugin-react";

// JUCE serves the built page from its own origin. A module script with a "crossorigin"
// attribute makes the browser send a CORS request that origin does not answer, so the
// script would not load. The page and its scripts are same-origin, so the attribute is not needed.
const stripCrossorigin = (): Plugin => ({
  name: "strip-crossorigin",
  transformIndexHtml: {
    order: "post",
    handler: (html) => html.replace(/ crossorigin/g, ""),
  },
});

export default defineConfig({
  base: "./",
  plugins: [react(), stripCrossorigin()],
  server: {
    port: 5173,
    strictPort: true,
    // @juce-framework/webview is a linked package that lives in ../JUCE, outside ui/.
    fs: { allow: [".."] },
  },
  build: {
    // CMake embeds everything in assets/ as BinaryData (see cmake/Assets.cmake).
    outDir: "../assets/ui",
    emptyOutDir: true,
    // Flat output with fixed names: BinaryData keeps file names but not folders,
    // and PluginEditor.cpp looks files up by name.
    assetsDir: "",
    modulePreload: false,
    rollupOptions: {
      output: {
        entryFileNames: "[name].js",
        chunkFileNames: "[name].js",
        assetFileNames: "[name][extname]",
      },
    },
  },
});
