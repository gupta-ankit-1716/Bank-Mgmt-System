const API = "";
let currentUser = null;
let customerData = null;

function showToast(msg, isError = false, targetId = "global-toast") {
  const el = document.getElementById(targetId);
  el.textContent = msg;
  el.className = isError ? "toast error" : "toast";
  el.classList.remove("hidden");
  setTimeout(() => el.classList.add("hidden"), 4500);
}

function switchAuthTab(tab) {
  document.getElementById("tab-login").classList.toggle("active", tab === "login");
  document.getElementById("tab-register").classList.toggle("active", tab === "register");
  document.getElementById("login-form").classList.toggle("hidden", tab !== "login");
  document.getElementById("register-form").classList.toggle("hidden", tab !== "register");
}

async function apiPost(path, payload) {
  const res = await fetch(API + path, {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify(payload)
  });
  const data = await res.json();
  if (!res.ok) throw new Error(data.error || "Request failed");
  return data;
}

async function handleRegister(e) {
  e.preventDefault();
  try {
    const data = await apiPost("/api/register", {
      userId: document.getElementById("reg-id").value.trim(),
      name: document.getElementById("reg-name").value.trim(),
      phone: document.getElementById("reg-phone").value.trim(),
      password: document.getElementById("reg-pass").value
    });
    showToast(data.message, false, "auth-msg");
    switchAuthTab("login");
  } catch (err) {
    showToast(err.message, true, "auth-msg");
  }
}

async function handleLogin(e) {
  e.preventDefault();
  try {
    currentUser = await apiPost("/api/login", {
      userId: document.getElementById("login-id").value.trim(),
      password: document.getElementById("login-pass").value
    });
    document.getElementById("auth-screen").classList.add("hidden");
    document.getElementById("app-shell").classList.remove("hidden");
    document.getElementById("topbar-welcome").textContent = `Operative: ${currentUser.name}`;

    if (currentUser.role === "EMPLOYEE") {
      document.getElementById("sidebar-role-tag").textContent = "PROFESSOR / ADMIN VAULT";
      document.getElementById("customer-nav").classList.add("hidden");
      document.getElementById("admin-nav").classList.remove("hidden");
      document.getElementById("topbar-balance-label").classList.add("hidden");
      showSection("admin-overview", document.querySelector("#admin-nav .nav-btn"));
      await loadAdminDashboard();
    } else {
      document.getElementById("sidebar-role-tag").textContent = "CUSTOMER VAULT";
      document.getElementById("customer-nav").classList.remove("hidden");
      document.getElementById("admin-nav").classList.add("hidden");
      document.getElementById("topbar-balance-label").classList.remove("hidden");
      showSection("cust-dashboard", document.querySelector("#customer-nav .nav-btn"));
      await loadCustomerDashboard();
    }
  } catch (err) {
    showToast(err.message, true, "auth-msg");
  }
}

function logout() {
  currentUser = null;
  document.getElementById("app-shell").classList.add("hidden");
  document.getElementById("auth-screen").classList.remove("hidden");
}

function showSection(sectionId, btn) {
  document.querySelectorAll(".view-section").forEach(s => s.classList.add("hidden"));
  document.getElementById(sectionId).classList.remove("hidden");
  if (btn) {
    btn.parentElement.querySelectorAll(".nav-btn").forEach(b => b.classList.remove("active"));
    btn.classList.add("active");
  }
}

async function loadCustomerDashboard() {
  const res = await fetch(`${API}/api/customer/${currentUser.userId}`);
  customerData = await res.json();

  document.getElementById("hero-name").textContent = customerData.name.toUpperCase();
  document.getElementById("hero-meta").textContent = `Vault ID: ${customerData.userId} | Comms: ${customerData.phone}`;
  const kycPill = document.getElementById("hero-kyc-pill");
  kycPill.textContent = customerData.kycVerified ? "KYC Cleared" : "KYC Pending Professor Approval";
  kycPill.className = customerData.kycVerified ? "status-pill verified" : "status-pill";

  const balStr = `₹${customerData.totalBalance.toFixed(2)}`;
  document.getElementById("topbar-balance").textContent = balStr;
  document.getElementById("kpi-balance").textContent = balStr;
  document.getElementById("kpi-acc-count").textContent = `${customerData.accounts.length} Active Account(s)`;

  document.getElementById("kpi-card-summary").textContent = `${customerData.cards.length} Card(s)`;
  document.getElementById("kpi-card-sub").textContent = customerData.cards.length
    ? `${customerData.cards[0].cardType} (*${customerData.cards[0].cardNumber.slice(-4)})`
    : "No cards minted";

  const totalLoan = customerData.loans.reduce((sum, l) => sum + l.outstandingBalance, 0);
  document.getElementById("kpi-loan").textContent = `₹${totalLoan.toFixed(2)}`;
  document.getElementById("kpi-loan-sub").textContent = `${customerData.loans.length} Active Facility(s)`;

  const optionsHtml = customerData.accounts
    .map(a => `<option value="${a.accountNumber}">${a.accountNumber} (${a.type} — ₹${a.balance.toFixed(2)})</option>`)
    .join("");
  ["qt-from", "wire-from", "dep-acc", "wit-acc"].forEach(id => {
    const el = document.getElementById(id);
    if (el) el.innerHTML = optionsHtml || `<option value="">No open accounts</option>`;
  });

  document.getElementById("accounts-table-body").innerHTML = customerData.accounts.map(a => `
    <tr>
      <td><strong>${a.accountNumber}</strong></td>
      <td>${a.type}</td>
      <td style="color:var(--gold);font-weight:700">₹${a.balance.toFixed(2)}</td>
      <td>${a.isBlocked ? "🔒 FROZEN" : "🟢 ACTIVE"}</td>
    </tr>
  `).join("");

  const recent = customerData.transactions.slice().reverse().slice(0, 6);
  document.getElementById("recent-txns-body").innerHTML = recent.map(t => `
    <tr>
      <td>${t.transactionId}</td>
      <td>${t.accountNumber}</td>
      <td>${t.timestamp}</td>
      <td><strong>${t.type}</strong></td>
      <td>₹${t.amount.toFixed(2)}</td>
      <td>₹${t.postBalance.toFixed(2)}</td>
    </tr>
  `).join("");

  renderFilteredLedger();

  document.getElementById("cards-list").innerHTML = customerData.cards.map(c => `
    <div class="item-box">
      <div>
        <strong>${c.cardType} • ${c.cardNumber}</strong><br/>
        <small style="color:var(--text-muted)">Debt: ₹${c.currentDebt.toFixed(2)} / Limit: ₹${c.creditLimit.toFixed(2)} • ${c.isBlocked ? "LOCKED" : "ACTIVE"}</small>
      </div>
      <button class="btn-sm ${c.isBlocked ? "" : "btn-danger"}" onclick="toggleCardBlock('${c.cardNumber}')">
        ${c.isBlocked ? "Unlock" : "Lock Card"}
      </button>
    </div>
  `).join("") || "<small style='color:var(--text-muted)'>No cards issued yet.</small>";

  const primaryAcc = customerData.accounts.length ? customerData.accounts[0].accountNumber : "";
  document.getElementById("loans-list").innerHTML = customerData.loans.map(l => `
    <div class="item-box">
      <div>
        <strong>${l.loanId} — ₹${l.principal.toFixed(2)} (${l.isApproved ? "APPROVED" : "PENDING"})</strong><br/>
        <small style="color:var(--text-muted)">EMI: ₹${l.emi.toFixed(2)}/mo • Remaining: ₹${l.outstandingBalance.toFixed(2)}</small>
      </div>
      ${l.isApproved && l.outstandingBalance > 0 && primaryAcc
        ? `<button class="btn-sm" onclick="repayLoan('${l.loanId}', '${primaryAcc}')">Pay EMI</button>`
        : ""}
    </div>
  `).join("") || "<small style='color:var(--text-muted)'>No active credit lines.</small>";

  document.getElementById("security-profile-details").innerHTML = `
    <div class="profile-row"><span>Full Name</span><strong>${customerData.name}</strong></div>
    <div class="profile-row"><span>Operative ID</span><strong>${customerData.userId}</strong></div>
    <div class="profile-row"><span>Registered Phone</span><strong>${customerData.phone}</strong></div>
    <div class="profile-row"><span>KYC Clearance</span><strong>${customerData.kycVerified ? "Verified & Active" : "Awaiting Employee Approval"}</strong></div>
    <div class="profile-row"><span>Encryption Standard</span><strong>FNV-1a 64-bit Salted Digest</strong></div>
  `;
}

function renderFilteredLedger() {
  if (!customerData) return;
  const filter = document.getElementById("ledger-filter").value;
  const txns = customerData.transactions.slice().reverse().filter(t => filter === "ALL" || t.type === filter);
  document.getElementById("full-ledger-body").innerHTML = txns.map(t => `
    <tr>
      <td>${t.transactionId}</td>
      <td>${t.accountNumber}</td>
      <td>${t.timestamp}</td>
      <td><strong>${t.type}</strong></td>
      <td>₹${t.amount.toFixed(2)}</td>
      <td>₹${t.postBalance.toFixed(2)}</td>
    </tr>
  `).join("");
}

function previewEMI() {
  const P = parseFloat(document.getElementById("loan-prin").value) || 0;
  const annual = parseFloat(document.getElementById("loan-rate").value) || 0;
  const n = parseInt(document.getElementById("loan-tenure").value, 10) || 1;
  let emi = 0;
  if (annual === 0) emi = P / n;
  else {
    const r = annual / (12 * 100);
    const f = Math.pow(1 + r, n);
    emi = (P * r * f) / (f - 1);
  }
  document.getElementById("emi-preview-val").textContent = `₹${emi.toFixed(2)} / mo`;
}

async function handleCreateAccount(e) {
  e.preventDefault();
  try {
    const data = await apiPost("/api/accounts", {
      accountNumber: document.getElementById("new-acc-num").value.trim(),
      customerId: currentUser.userId,
      type: document.getElementById("new-acc-type").value,
      initialBalance: parseFloat(document.getElementById("new-acc-bal").value)
    });
    showToast(data.message);
    await loadCustomerDashboard();
  } catch (err) { showToast(err.message, true); }
}

async function handleDeposit(e) {
  e.preventDefault();
  try {
    const data = await apiPost("/api/deposit", {
      accountNumber: document.getElementById("dep-acc").value,
      amount: parseFloat(document.getElementById("dep-amt").value)
    });
    showToast(data.message);
    await loadCustomerDashboard();
  } catch (err) { showToast(err.message, true); }
}

async function handleWithdraw(e) {
  e.preventDefault();
  try {
    const data = await apiPost("/api/withdraw", {
      accountNumber: document.getElementById("wit-acc").value,
      amount: parseFloat(document.getElementById("wit-amt").value)
    });
    showToast(data.message);
    await loadCustomerDashboard();
  } catch (err) { showToast(err.message, true); }
}

async function handleQuickTransfer(e) {
  e.preventDefault();
  try {
    const data = await apiPost("/api/transfer", {
      fromAccount: document.getElementById("qt-from").value,
      toAccount: document.getElementById("qt-to").value.trim(),
      amount: parseFloat(document.getElementById("qt-amount").value)
    });
    showToast(data.message);
    await loadCustomerDashboard();
  } catch (err) { showToast(err.message, true); }
}

async function handleDedicatedTransfer(e) {
  e.preventDefault();
  try {
    const data = await apiPost("/api/transfer", {
      fromAccount: document.getElementById("wire-from").value,
      toAccount: document.getElementById("wire-to").value.trim(),
      amount: parseFloat(document.getElementById("wire-amount").value)
    });
    showToast(data.message);
    await loadCustomerDashboard();
  } catch (err) { showToast(err.message, true); }
}

async function handleIssueCard(e) {
  e.preventDefault();
  try {
    const data = await apiPost("/api/cards/issue", {
      customerId: currentUser.userId,
      cardNumber: document.getElementById("card-num").value.trim(),
      pin: document.getElementById("card-pin").value,
      cardType: document.getElementById("card-type").value,
      creditLimit: parseFloat(document.getElementById("card-limit").value) || 0
    });
    showToast(data.message);
    await loadCustomerDashboard();
  } catch (err) { showToast(err.message, true); }
}

async function toggleCardBlock(cardNumber) {
  try {
    const data = await apiPost("/api/cards/block", { customerId: currentUser.userId, cardNumber });
    showToast(data.message);
    await loadCustomerDashboard();
  } catch (err) { showToast(err.message, true); }
}

async function handleApplyLoan(e) {
  e.preventDefault();
  try {
    const data = await apiPost("/api/loans/apply", {
      loanId: document.getElementById("loan-id").value.trim(),
      customerId: currentUser.userId,
      principal: parseFloat(document.getElementById("loan-prin").value),
      interestRate: parseFloat(document.getElementById("loan-rate").value),
      tenureMonths: parseInt(document.getElementById("loan-tenure").value, 10)
    });
    showToast(`${data.message} (EMI: ₹${data.emi.toFixed(2)}/mo)`);
    await loadCustomerDashboard();
  } catch (err) { showToast(err.message, true); }
}

async function repayLoan(loanId, fromAccount) {
  try {
    const data = await apiPost("/api/loans/repay", { loanId, fromAccount });
    showToast(data.message);
    await loadCustomerDashboard();
  } catch (err) { showToast(err.message, true); }
}

// --- ADMIN / EMPLOYEE ACTIONS ---
async function loadAdminDashboard() {
  const res = await fetch(`${API}/api/admin/overview`);
  const data = await res.json();

  document.getElementById("admin-total-accs").textContent = data.totalAccounts;
  document.getElementById("admin-liquidity").textContent = `₹${data.totalLiquidity.toFixed(2)}`;
  document.getElementById("admin-total-users").textContent = data.users.length;

  document.getElementById("admin-overview-accs").innerHTML = data.accounts.map(a => `
    <tr>
      <td><strong>${a.accountNumber}</strong></td>
      <td>${a.customerId}</td>
      <td>${a.type}</td>
      <td style="color:var(--gold);font-weight:700">₹${a.balance.toFixed(2)}</td>
      <td>${a.isBlocked ? "🔒 FROZEN" : "🟢 ACTIVE"}</td>
    </tr>
  `).join("");

  document.getElementById("admin-users-body").innerHTML = data.users.map(u => `
    <tr>
      <td><strong>${u.userId}</strong></td>
      <td>${u.name}</td>
      <td>${u.role}</td>
      <td>${u.details}</td>
      <td>
        ${u.role === "CUSTOMER" && !u.kycVerified
          ? `<button class="btn-sm" onclick="verifyKYC('${u.userId}')">Approve KYC</button>`
          : (u.role === "CUSTOMER" ? "✅ Cleared" : "Staff")}
      </td>
    </tr>
  `).join("");

  document.getElementById("admin-accs-body").innerHTML = data.accounts.map(a => `
    <tr>
      <td><strong>${a.accountNumber}</strong></td>
      <td>${a.customerId}</td>
      <td>${a.type}</td>
      <td>₹${a.balance.toFixed(2)}</td>
      <td>
        <button class="btn-sm ${a.isBlocked ? "" : "btn-danger"}" onclick="toggleAccountBlock('${a.accountNumber}', ${!a.isBlocked})">
          ${a.isBlocked ? "Unfreeze" : "Freeze Vault"}
        </button>
      </td>
    </tr>
  `).join("");

  document.getElementById("admin-loans-body").innerHTML = data.loans.map(l => `
    <tr>
      <td><strong>${l.loanId}</strong></td>
      <td>${l.customerId}</td>
      <td>₹${l.principal.toFixed(2)}</td>
      <td>₹${l.emi.toFixed(2)}</td>
      <td>₹${l.outstandingBalance.toFixed(2)}</td>
      <td>
        ${!l.isApproved
          ? `<button class="btn-sm" onclick="approveLoan('${l.loanId}')">Approve & Disburse</button>`
          : "✅ Active"}
      </td>
    </tr>
  `).join("");
}

async function verifyKYC(customerId) {
  try {
    const data = await apiPost("/api/admin/kyc", { customerId });
    showToast(data.message);
    await loadAdminDashboard();
  } catch (err) { showToast(err.message, true); }
}

async function toggleAccountBlock(accountNumber, isBlocked) {
  try {
    const data = await apiPost("/api/admin/account-block", { accountNumber, isBlocked });
    showToast(data.message);
    await loadAdminDashboard();
  } catch (err) { showToast(err.message, true); }
}

async function approveLoan(loanId) {
  try {
    const data = await apiPost("/api/admin/loan-approve", { loanId });
    showToast(data.message);
    await loadAdminDashboard();
  } catch (err) { showToast(err.message, true); }
}

async function handleApplyInterest() {
  try {
    const data = await apiPost("/api/admin/apply-interest", {});
    showToast(`${data.message} (${data.accountsUpdated} accounts updated)`);
    await loadAdminDashboard();
  } catch (err) { showToast(err.message, true); }
}