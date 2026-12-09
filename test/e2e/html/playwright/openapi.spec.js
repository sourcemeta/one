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

  test('names itself as a description rather than a schema in its summaries',
    async ({ page }) => {
    await page.goto(`${PAGE}?tab=dependencies`);
    const dependencies = page.locator(
      '[data-sourcemeta-ui-tab-id="dependencies"]');
    await expect(dependencies).toContainText('This OpenAPI description has');

    await page.goto(`${PAGE}?tab=dependents`);
    const dependents = page.locator(
      '[data-sourcemeta-ui-tab-id="dependents"]');
    await expect(dependents).toContainText('This OpenAPI description has');
  });

  test('marks only the dependencies that are themselves descriptions',
    async ({ page }) => {
    await page.goto(`${PAGE}?tab=dependencies`);
    const panel = page.locator('[data-sourcemeta-ui-tab-id="dependencies"]');

    const description = panel.locator('tbody tr').filter({
      hasText: '/test/openapi/publishers'
    });
    await expect(description).toHaveCount(1);
    await expect(description).toContainText('OpenAPI');

    // The far end is a schema here, so nothing claims otherwise
    const schema = panel.locator('tbody tr').filter({
      hasText: '/test/schemas/absolute-refs'
    });
    await expect(schema).toHaveCount(1);
    await expect(schema.locator('.badge').filter({ hasText: 'OpenAPI' }))
      .toHaveCount(0);
  });

  test('loads the document into the viewer', async ({ page }) => {
    await page.goto(PAGE);

    const viewer = page.locator(
      '[data-sourcemeta-ui-editor="/test/openapi/bookstore"]');
    await expect(viewer).toHaveCount(1);
    await expect(viewer.locator('.cm-editor')).toBeVisible();
  });
});

test.describe('An OpenAPI description among a schema dependents', () => {
  test('marks the dependent that is an OpenAPI description',
    async ({ page }) => {
    await page.goto('/test/schemas/absolute-refs?tab=dependents');
    const panel = page.locator('[data-sourcemeta-ui-tab-id="dependents"]');
    await expect(panel).not.toHaveClass(/d-none/);

    const row = panel.locator('tbody tr').filter({
      hasText: '/test/openapi/bookstore'
    });
    await expect(row).toHaveCount(1);
    await expect(row).toContainText('OpenAPI');

    // A schema page still speaks of itself as a schema
    await expect(panel).toContainText('This schema has');
  });
});

test.describe('An OpenAPI description in a directory listing', () => {
  test.beforeEach(async ({ page }) => {
    await page.goto('/test/openapi/');
  });

  test('is listed beside the schemas of that directory', async ({ page }) => {
    const table = page.locator('table').first();
    await expect(table.locator('a[href="/test/openapi/bookstore"]'))
      .toBeVisible();
    await expect(table.locator('a[href="/test/openapi/product"]'))
      .toBeVisible();
  });

  test('is badged with its revision', async ({ page }) => {
    const row = page.locator('tr:has(a[href="/test/openapi/bookstore"])');
    await expect(row).toContainText('OpenAPI 3.1');
  });

  test('is counted under APIs rather than under Schemas', async ({ page }) => {
    await page.goto('/');

    const headers = page.locator('thead').first().locator('th');
    await expect(headers.nth(4)).toHaveText('Schemas');
    await expect(headers.nth(5)).toHaveText('APIs');

    // Only a directory entry carries the counts, and this one holds both kinds
    const cells = page.locator('tr:has(a[href="/test/"])').locator('td');
    await expect(cells.nth(4)).toHaveText('57');
    await expect(cells.nth(5)).toHaveText('2');
  });
});
