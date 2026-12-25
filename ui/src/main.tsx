// Must stay first: it prepares window.__JUCE__ before @juce-framework/webview is loaded.
import "./juce/mockJuce";

import { StrictMode } from "react";
import { createRoot } from "react-dom/client";
import App from "./App";
import "./index.css";

createRoot(document.getElementById("root")!).render(
  <StrictMode>
    <App />
  </StrictMode>,
);
