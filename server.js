const express = require("express");
const { execFile } = require("child_process");
const path = require("path");
const fs = require("fs");

const app = express();
const PORT = process.env.PORT || 3000;

const BINARY_NAME = process.platform === "win32" ? "library_search.exe" : "library_search";
const BINARY_PATH = path.join(__dirname, BINARY_NAME);

// Serve from 'public' first, then fall back to root if uploaded flat to GitHub
app.use(express.static(path.join(__dirname, "public")));
app.use(express.static(__dirname));

app.get("/", (req, res) => {
  const publicIndex = path.join(__dirname, "public", "index.html");
  const rootIndex = path.join(__dirname, "index.html");

  if (fs.existsSync(publicIndex)) {
    res.sendFile(publicIndex);
  } else if (fs.existsSync(rootIndex)) {
    res.sendFile(rootIndex);
  } else {
    res.status(404).send("index.html not found.");
  }
});

app.get("/api/search", (req, res) => {
  const title = (req.query.title || "").trim();
  const author = (req.query.author || "").trim();
  const tag = (req.query.tag || "").trim();
  const lang = (req.query.lang || "").trim();

  execFile(
    BINARY_PATH,
    [title, author, tag, lang],
    { cwd: __dirname, timeout: 3000 },
    (error, stdout, stderr) => {
      if (error) {
        console.error("C binary error:", error.message, stderr);
        return res.status(500).json({ error: "Search execution failed." });
      }

      try {
        const data = JSON.parse(stdout);
        res.json(data);
      } catch (err) {
        console.error("Invalid JSON from C:", stdout);
        res.status(500).json({ error: "Invalid response format from C engine." });
      }
    }
  );
});

app.listen(PORT, "0.0.0.0", () => {
  console.log(`Library search running on port ${PORT}`);
});
