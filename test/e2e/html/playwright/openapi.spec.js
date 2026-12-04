import { test, expect } from '@playwright/test';

const PAGE = '/test/openapi/bookstore';

test.describe('OpenAPI description page', () => {
  test('renders the title and the summary', async ({ page }) => {
    await page.goto(PAGE);

    const heading = page.getByRole('heading', { name: 'Bookstore' });
    await expect(heading).toBeVisible();

    await expect(page.locator('div.text-secondary > p'))
      .toHaveText('What a listing says of this API');
  });

  test('reports the revision rather than a JSON Schema dialect',
    async ({ page }) => {
    await page.goto(PAGE);

    const row = page.locator('tr:has(th:text-is("Revision"))');
    await expect(row).toBeVisible();
    await expect(row).toContainText('OpenAPI 3.1');

    // A description answers to an OpenAPI revision, so the rows a schema
    // carries for its dialect are not offered here
    await expect(page.locator('tr:has(th:text-is("Base Dialect"))'))
      .toHaveCount(0);
    await expect(page.locator('tr:has(th:text-is("Dialect"))'))
      .toHaveCount(0);
  });

  test('offers the document and its bundled form', async ({ page }) => {
    await page.goto(PAGE);

    await expect(page.locator(
      'a[href="/test/openapi/bookstore.json"]')).toBeVisible();
    await expect(page.locator(
      'a[href="/test/openapi/bookstore.json?bundle=1"]')).toBeVisible();
  });

  test('drops the panels a description has no artifact for',
    async ({ page }) => {
    await page.goto(PAGE);

    // An instance cannot be evaluated against a description, and every
    // description reports no examples, so neither surface appears
    await expect(page.locator(
      '[data-sourcemeta-ui-tab-target="examples"]')).toHaveCount(0);
    await expect(page.getByText('Use with')).toHaveCount(0);
  });

  test('defaults to the dependencies tab on load', async ({ page }) => {
    await page.goto(PAGE);

    const dependenciesTab = page.locator(
      '[data-sourcemeta-ui-tab-target="dependencies"]');
    await expect(dependenciesTab).toHaveClass(/active/);

    const dependenciesPanel = page.locator(
      '[data-sourcemeta-ui-tab-id="dependencies"]');
    await expect(dependenciesPanel).not.toHaveClass(/d-none/);

    const healthPanel = page.locator('[data-sourcemeta-ui-tab-id="health"]');
    await expect(healthPanel).toHaveClass(/d-none/);

    expect(page.url()).not.toContain('tab=');
  });

  test('clicking a tab updates the query parameter and panel visibility',
    async ({ page }) => {
    await page.goto(PAGE);

    const dependenciesTab = page.locator(
      '[data-sourcemeta-ui-tab-target="dependencies"]');
    await expect(dependenciesTab).toHaveClass(/active/);

    const healthTab = page.locator('[data-sourcemeta-ui-tab-target="health"]');
    await healthTab.click();

    await expect(page).toHaveURL(/tab=health/);
    await expect(healthTab).toHaveClass(/active/);
    await expect(dependenciesTab).not.toHaveClass(/active/);

    const healthPanel = page.locator('[data-sourcemeta-ui-tab-id="health"]');
    await expect(healthPanel).not.toHaveClass(/d-none/);
    const dependenciesPanel = page.locator(
      '[data-sourcemeta-ui-tab-id="dependencies"]');
    await expect(dependenciesPanel).toHaveClass(/d-none/);
  });

  test('lists the quality errors measured over its Schema Objects',
    async ({ page }) => {
    await page.goto(`${PAGE}?tab=health`);

    const healthPanel = page.locator('[data-sourcemeta-ui-tab-id="health"]');
    await expect(healthPanel).not.toHaveClass(/d-none/);
    await expect(healthPanel).toContainText(
      'This OpenAPI description has 1 quality error.');
    await expect(healthPanel).toContainText(
      'unnecessary_allof_ref_wrapper_modern');

    // The pointer a finding names is document relative, so it reaches into
    // the Schema Object rather than stopping at the document
    await expect(healthPanel).toContainText(
      '/components/schemas/Book/properties/author/allOf/0/$ref');
  });

  test('loads the document into the viewer', async ({ page }) => {
    await page.goto(PAGE);

    const viewer = page.locator(
      '[data-sourcemeta-ui-editor="/test/openapi/bookstore"]');
    await expect(viewer).toHaveCount(1);
    await expect(viewer.locator('.cm-editor')).toBeVisible();
  });
});
